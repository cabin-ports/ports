// Opens no socket: a node would, so only librats' socket-free API is called.
#include <librats/bittorrent/bencode.h>
#include <librats/core/address.h>
#include <librats/core/endpoint_parse.h>
#include <librats/core/ip_address.h>
#include <librats/core/socket.h>
#include <librats/crypto/crc32.h>
#include <librats/crypto/noise.h>
#include <librats/crypto/sha1.h>
#include <librats/dht/bep42.h>
#include <librats/dht/id.h>
#include <librats/dht/krpc.h>
#include <librats/nat/stun.h>
#include <librats/peer/peer_id.h>
#include <librats/util/features.h>
#include <librats/util/http.h>
#include <librats/util/json.h>
#include <librats/util/network_utils.h>
#include <librats/util/version.h>
#include <librats/wire/frame.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int failures = 0;

#define CHECK(c)                                                                  \
    do {                                                                          \
        if (!(c)) {                                                               \
            std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #c);  \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

std::string hex(const uint8_t* p, size_t n) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        out += digits[p[i] >> 4];
        out += digits[p[i] & 15];
    }
    return out;
}

std::vector<uint8_t> unhex(const std::string& s) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i + 1 < s.size(); i += 2)
        out.push_back(static_cast<uint8_t>(std::stoi(s.substr(i, 2), nullptr, 16)));
    return out;
}

void version() {
    using namespace librats;
    CHECK(version::MAJOR == 3 && version::MINOR == 0 && version::PATCH == 7);
    CHECK(version::BUILD == 0);
    CHECK(std::string(version::STRING) == "3.0.7.0");
    CHECK(std::string(LIBRATS_VERSION_STRING) == "3.0.7.0");
    CHECK(std::string(version::GIT_DESCRIBE) == "3.0.7");

    std::ostringstream captured;
    std::streambuf* old = std::cout.rdbuf(captured.rdbuf());
    version::rats_print_version_info();
    std::cout.rdbuf(old);
    CHECK(captured.str() == "Version: 3.0.7.0\nGit: 3.0.7\nBuild: 0\n");

    bool optional_modules = false;
#if defined(RATS_SEARCH_FEATURES) || defined(RATS_STORAGE) || defined(RATS_IMPORT_DLL)
    optional_modules = true;
#endif
    CHECK(!optional_modules);
}

// FIPS 180-1 and the CRC-32 check value.
void checksums() {
    using librats::SHA1;
    CHECK(SHA1::hash("abc") == "a9993e364706816aba3e25717850c26c9cd0d89d");
    CHECK(SHA1::hash("") == "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    const std::string m448 = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    const auto raw = SHA1::hash_raw(reinterpret_cast<const uint8_t*>(m448.data()), m448.size());
    CHECK(hex(raw.data(), raw.size()) == "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    SHA1 million;
    const std::string thousand(1000, 'a');
    for (int i = 0; i < 1000; ++i) million.update(thousand);
    CHECK(million.finalize() == "34aa973cd4c4daa4f61eeb2bdbad27316534016f");

    CHECK(librats::CRC32::calculate(std::string("123456789")) == 0xCBF43926u);
    CHECK(librats::CRC32::calculate(std::string()) == 0u);
    librats::CRC32 crc;
    crc.update(std::string("1234"));
    crc.update(std::vector<uint8_t>{'5', '6', '7', '8', '9'});
    CHECK(crc.finalize() == 0xCBF43926u);
}

// BEP 3's examples; the decoder accepts any key order, rejects duplicates and
// non-canonical integers, and encodes keys sorted.
void bencode() {
    using namespace librats;
    BencodeValue spam = bencode::decode(std::string("d4:spaml1:a1:bee"));
    CHECK(spam.is_dict() && spam.size() == 1);
    CHECK(spam["spam"].is_list() && spam["spam"].size() == 2);
    CHECK(spam["spam"][1].as_string() == "b");

    BencodeValue d = BencodeValue::create_dict();
    d["spam"] = BencodeValue("eggs");
    d["cow"] = BencodeValue("moo");
    CHECK(d.encode_string() == "d3:cow3:moo4:spam4:eggse");

    auto unsorted = bencode::try_decode(std::string_view("d1:bi2e1:ai-3ee"));
    CHECK(unsorted && (*unsorted)["a"].as_integer() == -3);
    CHECK(unsorted && unsorted->encode_string() == "d1:ai-3e1:bi2ee");
    CHECK(bencode::encode_string(BencodeValue(std::string("a\0b", 3))) == std::string("3:a\0b", 5));
    CHECK(bencode::encode_string(BencodeValue(std::int64_t{-42})) == "i-42e");

    for (const char* bad : {"i03e", "i-0e", "ie", "d1:ai1e1:ai2ee", "4:spamx", "5:spam", "l"})
        CHECK(!bencode::try_decode(std::string_view(bad)));
    CHECK(!bencode::try_decode(std::string(1000, 'l') + std::string(1000, 'e')));
    bool threw = false;
    try {
        BencodeDecoder::decode(std::string("i03e"));
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);
}

void json() {
    using librats::Json;
    const std::string text = R"({"name":"rats","n":[1,-2,2.5,true,null],"o":{}})";
    Json j = Json::parse(text);
    CHECK(j.dump() == text);
    CHECK(j["name"].get<std::string>() == "rats");
    CHECK(j["n"].size() == 5 && j["n"][1].get<int>() == -2 && j["n"][2].get<double>() == 2.5);
    CHECK(j["n"][3].get<bool>() && j["n"][4].is_null());
    CHECK(j.value("missing", 7) == 7 && !j.contains("missing"));

    Json big = Json::parse("18446744073709551615");
    CHECK(big.is_number_unsigned() && big.get<uint64_t>() == UINT64_MAX);
    CHECK(Json(3.0).dump() == "3.0");
    CHECK(Json(std::string("a\"b\\\n\x01")).dump() == "\"a\\\"b\\\\\\n\\u0001\"");
    CHECK(Json::parse("\"\\u00e9\\ud83d\\ude00\"").get<std::string>() == "\xc3\xa9\xf0\x9f\x98\x80");

    Json o = Json::object();
    o["b"] = 1;
    o["a"] = Json::array();
    o["a"].push_back("x");
    CHECK(o.dump() == R"({"b":1,"a":["x"]})");
    CHECK(o.dump(2) == "{\n  \"b\": 1,\n  \"a\": [\n    \"x\"\n  ]\n}");

    CHECK(Json::parse("{\"a\":}", nullptr, false).is_discarded());
    bool threw = false;
    try {
        Json::parse("[1,]");
    } catch (const librats::JsonError&) {
        threw = true;
    }
    CHECK(threw);
}

void addresses() {
    using namespace librats;
    auto v6 = IpAddress::parse("2001:0db8:0000:0000:0000:0000:0000:0001");
    CHECK(v6 && v6->is_v6() && v6->to_string() == "2001:db8::1");
    auto v4 = IpAddress::parse("192.0.2.33");
    CHECK(v4 && v4->is_v4() && v4->bytes().size() == 4 && v4->bytes().data()[3] == 33);
    CHECK(!IpAddress::parse("1.2.3.256") && !IpAddress::parse("example.com"));

    CHECK(parse_port("65535") == uint16_t{65535});
    CHECK(!parse_port("65536") && !parse_port("0") && !parse_port("8a") && !parse_port(""));
    auto hp = split_host_port("example.com:80");
    CHECK(hp && hp->first == "example.com" && hp->second == 80);
    hp = split_host_port("[::1]:8080");
    CHECK(hp && hp->first == "::1" && hp->second == 8080);
    CHECK(!split_host_port("::1:80") && !split_host_port("host:"));

    auto a = Address::parse("[2001:db8::1]:443");
    CHECK(a && a->port == 443 && a->to_string() == "[2001:db8::1]:443");
    auto b = Address::parse("192.0.2.33:6881");
    CHECK(b && b->ip == *v4 && b->to_string() == "192.0.2.33:6881");
    CHECK(!Address::parse("example.com:80"));

    http::Url url;
    CHECK(http::parse_url("HTTP://user:pw@Example.com:8080/a?b=1", url));
    CHECK(url.scheme == "http" && url.host == "Example.com" && url.port == 8080 && url.path == "/a?b=1");
    CHECK(http::parse_url("https://[::1]", url));
    CHECK(url.host == "::1" && url.port == 443 && url.path == "/");
    CHECK(!http::parse_url("http://host:0/", url) && !http::parse_url("http://:80/", url) &&
          !http::parse_url("example.com", url));

    for (const char* ip : {"8.8.8.8", "172.32.0.1", "2001:4860::8888"})
        CHECK(network_utils::is_public_ip(std::string(ip)));
    for (const char* ip : {"10.1.2.3", "172.16.0.1", "192.168.1.1", "169.254.1.1", "100.64.0.1",
                           "127.0.0.1", "224.0.0.251", "::1", "fe80::1", "fd00::1", "ff02::1"})
        CHECK(!network_utils::is_public_ip(std::string(ip)));
    CHECK(network_utils::is_valid_ipv4("192.0.2.1") && !network_utils::is_valid_ipv4("192.0.2"));
    CHECK(network_utils::is_valid_ipv6("::1") && network_utils::is_hostname("example.com"));
}

void framing() {
    using namespace librats;
    Bytes block;
    const std::string hi = "hi";
    framer::encode_block(block, ByteView(hi));
    CHECK((block == Bytes{0, 0, 0, 2, 'h', 'i'}));
    auto partial = framer::try_take_block(block.data(), 5);
    CHECK(partial.status == framer::Block::Incomplete && partial.needed == 6);
    auto whole = framer::try_take_block(block.data(), block.size());
    CHECK(whole.status == framer::Block::Ok && whole.consumed == 6 && whole.body.size() == 2 &&
          whole.body.data()[1] == 'i');
    const uint8_t huge[] = {0x04, 0x00, 0x00, 0x01};
    CHECK(framer::try_take_block(huge, sizeof huge).status == framer::Block::Error);

    Bytes msg;
    const std::string xyz = "xyz";
    framer::encode_message(msg, FrameHeader{MessageType::Typed, 0x5a, 0x1234}, ByteView(xyz));
    CHECK((msg == Bytes{7, 0x5a, 0x12, 0x34, 'x', 'y', 'z'}));
    auto parsed = framer::parse_message(ByteView(msg));
    CHECK(parsed.ok && parsed.frame.header.type == MessageType::Typed);
    CHECK(parsed.frame.header.flags == 0x5a && parsed.frame.header.channel == 0x1234);
    CHECK(parsed.frame.payload.size() == 3 && parsed.frame.payload.data()[0] == 'x');
    CHECK(!framer::parse_message(ByteView(msg.data(), 3)).ok);
}

// RFC 7748 6.1 keys: PeerId is SHA-256 of the public key, and a Noise XX
// handshake between them runs in memory.
void identity() {
    using namespace librats;
    const auto alice_priv = unhex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a");
    const auto bob_priv = unhex("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb");
    NoiseKeyPair alice, bob;
    std::memcpy(alice.private_key, alice_priv.data(), 32);
    std::memcpy(bob.private_key, bob_priv.data(), 32);
    noise_derive_public_key(alice.private_key, alice.public_key);
    noise_derive_public_key(bob.private_key, bob.public_key);
    alice.has_keys = bob.has_keys = true;
    CHECK(hex(alice.public_key, 32) == "8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a");
    CHECK(hex(bob.public_key, 32) == "de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f");

    const PeerId id = PeerId::from_public_key(alice.public_key, 32);
    CHECK(id.to_hex() == "300c9c9603b92a4b39ed3958bf9240114804db4fd373012c0ca47432d63425ae");
    CHECK(id.short_hex() == "300c9c96" && !id.is_zero() && PeerId().is_zero());
    auto back = PeerId::from_hex("300C9C9603B92A4B39ED3958BF9240114804DB4FD373012C0CA47432D63425AE");
    CHECK(back && *back == id);
    CHECK(!PeerId::from_hex("300c") && !PeerId::from_hex(std::string(64, 'g')));

    NoiseSession initiator, responder;
    CHECK(initiator.start(true, &alice) == NoiseError::OK);
    CHECK(responder.start(false, &bob) == NoiseError::OK);
    uint8_t m1[256], m2[256], m3[256], unused[256];
    size_t n1 = sizeof m1, n2 = sizeof m2, n3 = sizeof m3, n4 = sizeof unused;
    bool send = false;
    CHECK(initiator.handshake_step(nullptr, 0, m1, &n1, &send) == NoiseError::OK && send && n1 == 32);
    CHECK(responder.handshake_step(m1, n1, m2, &n2, &send) == NoiseError::OK && send && n2 == 96);
    CHECK(initiator.handshake_step(m2, n2, m3, &n3, &send) == NoiseError::OK && send && n3 == 64);
    CHECK(responder.handshake_step(m3, n3, unused, &n4, &send) == NoiseError::OK && !send);
    CHECK(initiator.is_handshake_complete() && responder.is_handshake_complete());
    CHECK(std::memcmp(initiator.get_remote_static_public(), bob.public_key, 32) == 0);
    CHECK(std::memcmp(responder.get_remote_static_public(), alice.public_key, 32) == 0);
    CHECK(initiator.get_handshake_hash() == responder.get_handshake_hash());
    const uint8_t hello[] = {'h', 'e', 'l', 'l', 'o'};
    uint8_t sealed[5 + NOISE_TAG_SIZE], opened[5];
    CHECK(initiator.encrypt(hello, 5, sealed) == sizeof sealed);
    CHECK(responder.decrypt(sealed, sizeof sealed, opened) == 5 && std::memcmp(opened, hello, 5) == 0);
    CHECK(responder.encrypt(hello, 5, sealed) == sizeof sealed);
    sealed[0] ^= 1;
    CHECK(initiator.decrypt(sealed, sizeof sealed, opened) == NOISE_DECRYPT_FAILED);

    // The Noise spec's ChaChaPoly nonce (four zero bytes, then n little-endian);
    // expected bytes from pyca/cryptography.
    const auto key = unhex("808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9f");
    const std::string ad = "noise ad", pt = "librats";
    NoiseCipherState tx, rx;
    tx.initialize_key(key.data());
    rx.initialize_key(key.data());
    tx.set_nonce(7);
    rx.set_nonce(7);
    uint8_t ct[7 + NOISE_TAG_SIZE], out[7];
    CHECK(tx.encrypt_with_ad(reinterpret_cast<const uint8_t*>(ad.data()), ad.size(),
                             reinterpret_cast<const uint8_t*>(pt.data()), pt.size(), ct) == sizeof ct);
    CHECK(hex(ct, sizeof ct) == "9c891d91ab361ab0d57ad5a490d4df923281b079774bb8");
    CHECK(tx.get_nonce() == 8);
    CHECK(rx.decrypt_with_ad(reinterpret_cast<const uint8_t*>(ad.data()), ad.size(), ct, sizeof ct,
                             out) == 7 && std::memcmp(out, "librats", 7) == 0);
}

// BEP 42's table, and BEP 5's KRPC examples.
void dht() {
    using namespace librats;
    struct Vector { const char* ip; const char* id; };
    const Vector bep42[] = {
        {"124.31.75.21", "5fbfbff10c5d6a4ec8a88e4c6ab4c28b95eee401"},
        {"21.75.31.124", "5a3ce9c14e7a08645677bbd1cfe7d8f956d53256"},
        {"65.23.51.170", "a5d43220bc8f112a3d426c84764f8c2a1150e616"},
        {"84.124.73.14", "1b0321dd1bb1fe518101ceef99462b947a01ff41"},
        {"43.213.53.83", "e56f6cbf5b7c4be0237986d5243b87aa6d51305a"},
    };
    for (const Vector& v : bep42) {
        dht::NodeId id = dht::from_hex(v.id);
        CHECK(dht::to_hex(id) == v.id);
        CHECK(dht::verify_node_id_for_ip(id, std::string(v.ip)));
        id[1] ^= 0x10;
        CHECK(!dht::verify_node_id_for_ip(id, std::string(v.ip)));
        CHECK(dht::verify_node_id_for_ip(id, std::string("10.0.0.1")));
    }
    std::mt19937 rng(42);
    dht::NodeId generated{};
    const IpAddress public_ip = *IpAddress::parse("124.31.75.21");
    CHECK(dht::generate_node_id_from_ip(public_ip, generated, rng));
    CHECK(dht::verify_node_id_for_ip(generated, public_ip));
    CHECK(dht::ip_too_close(*IpAddress::parse("1.2.3.4"), *IpAddress::parse("1.2.3.200")));
    CHECK(!dht::ip_too_close(*IpAddress::parse("1.2.3.4"), *IpAddress::parse("1.2.4.4")));

    const dht::NodeId querier = KrpcProtocol::string_to_node_id("abcdefghij0123456789");
    const dht::NodeId target = KrpcProtocol::string_to_node_id("mnopqrstuvwxyz123456");
    auto text = [](const std::vector<uint8_t>& b) { return std::string(b.begin(), b.end()); };
    CHECK(text(KrpcProtocol::encode_message(KrpcProtocol::create_ping_query("aa", querier))) ==
          "d1:ad2:id20:abcdefghij0123456789e1:q4:ping1:t2:aa1:y1:qe");
    const auto find = KrpcProtocol::encode_message(KrpcProtocol::create_find_node_query("aa", querier, target));
    CHECK(text(find) ==
          "d1:ad2:id20:abcdefghij01234567896:target20:mnopqrstuvwxyz123456e1:q9:find_node1:t2:aa1:y1:qe");
    CHECK(text(KrpcProtocol::encode_message(KrpcProtocol::create_error(
              "aa", KrpcErrorCode::GenericError, "A Generic Error Ocurred"))) ==
          "d1:eli201e23:A Generic Error Ocurrede1:t2:aa1:y1:ee");
    auto decoded = KrpcProtocol::decode_message(find);
    CHECK(decoded && decoded->type == KrpcMessageType::Query && decoded->transaction_id == "aa");
    CHECK(decoded && decoded->query_type == KrpcQueryType::FindNode && decoded->target_id == target &&
          decoded->sender_id == querier);
    CHECK(!KrpcProtocol::decode_message(std::vector<uint8_t>{'i', '1', 'e'}));

    const Address peer(*IpAddress::parse("1.2.3.4"), 6881);
    CHECK(KrpcProtocol::compact_peer_info(peer) == std::string("\x01\x02\x03\x04\x1a\xe1", 6));
    const auto peers = KrpcProtocol::parse_compact_peer_info(KrpcProtocol::compact_peer_info(peer));
    CHECK(peers.size() == 1 && peers[0] == peer);
}

// RFC 5769 2.2, the sample IPv4 Binding response.
void stun() {
    using namespace librats;
    const auto bytes = unhex(
        "0101003c2112a442b7e7a701bc34d686fa87dfae8022000b7465737420766563746f7220"
        "002000080001a147e112a643000800142b91f599fd9e90c38c7489f92af9ba53f06be7d7"
        "80280004c07d4c96");
    CHECK(StunMessage::is_stun_message(bytes));
    auto msg = StunMessage::deserialize(bytes);
    CHECK(msg && msg->is_success_response() && msg->get_method() == StunMethod::Binding);
    CHECK(msg && hex(msg->transaction_id.data(), 12) == "b7e7a701bc34d686fa87dfae");
    auto mapped = msg ? msg->get_xor_mapped_address() : std::nullopt;
    CHECK(mapped && mapped->family == StunAddressFamily::IPv4 && mapped->address == "192.0.2.1" &&
          mapped->port == 32853 && mapped->to_string() == "192.0.2.1:32853");
    const StunAttribute* software = msg ? msg->find_attribute(StunAttributeType::Software) : nullptr;
    CHECK(software && std::string(software->value.begin(), software->value.end()) == "test vector");
    CHECK(!StunMessage::is_stun_message(std::vector<uint8_t>(bytes.begin(), bytes.begin() + 19)));
}

}  // namespace

int main() {
    // WSAStartup on Windows, which inet_pton and inet_ntop want; no socket.
    librats::init_socket_library();
    version();
    checksums();
    bencode();
    json();
    addresses();
    framing();
    identity();
    dht();
    stun();
    if (failures == 0) std::puts("librats C++ API: ok");
    return failures != 0;
}
