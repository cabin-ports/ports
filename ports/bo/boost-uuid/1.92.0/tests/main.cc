// Boost.UUID: name-based (v5, v3) generation against known vectors, string parsing, nil UUIDs,
// string round trips, and time-based (v1) generation from shared atomic state.
#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_io.hpp>
#include <boost/uuid/name_generator_sha1.hpp>
#include <boost/uuid/name_generator_md5.hpp>
#include <boost/uuid/string_generator.hpp>
#include <boost/uuid/nil_generator.hpp>
#include <boost/uuid/namespaces.hpp>
#include <boost/uuid/time_generator_v1.hpp>
#include <atomic>
#include <string>

int main() {
    using namespace boost::uuids;

    boost::uuids::uuid v5 = name_generator_sha1(ns::dns())("www.boost.org");
    if (to_string(v5) != "ccb046db-74eb-53c9-9b6b-3ce5740dd29e") return 1;
    if (v5.version() != boost::uuids::uuid::version_name_based_sha1) return 1;

    boost::uuids::uuid v3 = name_generator_md5(ns::dns())("www.boost.org");
    if (to_string(v3) != "1c279409-7f03-32bc-be93-35ddcdf48536") return 1;

    boost::uuids::uuid parsed = string_generator()("{ccb046db-74eb-53c9-9b6b-3ce5740dd29e}");
    if (parsed != v5 || parsed == v3) return 1;

    boost::uuids::uuid n = nil_uuid();
    if (!n.is_nil() || v5.is_nil() || to_string(n) != "00000000-0000-0000-0000-000000000000") return 1;

    // Two v1 generators share one std::atomic state: each UUID continues from the previous one,
    // whichever generator made it, with a later timestamp or else the next clock sequence.
    time_generator_v1::state_type initial = {};
    initial.clock_seq = 0x1234;
    std::atomic<time_generator_v1::state_type> shared(initial);
    boost::uuids::uuid::node_type const node = {{0x01, 0x23, 0x45, 0x67, 0x89, 0xab}};
    time_generator_v1 a(node, shared), b(node, shared);
    boost::uuids::uuid t[4] = {a(), b(), a(), b()};
    if (t[0].clock_seq() != 0x1234) return 1;
    for (int i = 0; i < 4; ++i) {
        if (t[i].version() != boost::uuids::uuid::version_time_based) return 1;
        if (t[i].variant() != boost::uuids::uuid::variant_rfc_4122) return 1;
        if (t[i].node_identifier() != node) return 1;
        if (i == 0) continue;
        bool later = t[i].timestamp_v1() > t[i - 1].timestamp_v1();
        if (t[i].clock_seq() != (later ? t[i - 1].clock_seq() : ((t[i - 1].clock_seq() + 1) & 0x3FFF))) return 1;
    }
    time_generator_v1::state_type last = shared.load();
    if (last.timestamp != t[3].timestamp_v1() || last.clock_seq != t[3].clock_seq()) return 1;

    return n < v5 ? 0 : 1;
}
