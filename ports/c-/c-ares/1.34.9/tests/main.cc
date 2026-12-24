#ifndef _WIN32
#include <arpa/nameser.h>
#endif
#include <ares.h>
#include <ares_nameser.h>

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

struct Record {
  ares_dns_record_t *get;
  Record() : get(NULL) {}
  ~Record() { ares_dns_record_destroy(get); }

private:
  Record(const Record &);
  Record &operator=(const Record &);
};

// Writes a mail server record, reads it back, and returns what it holds.
static std::string round_trip() {
  Record created;
  ares_dns_rr_t *mail = NULL;
  unsigned char *bytes = NULL;
  size_t length = 0;
  if (ares_dns_record_create(&created.get, 7, ARES_FLAG_QR, ARES_OPCODE_QUERY,
                             ARES_RCODE_NOERROR) != ARES_SUCCESS ||
      ares_dns_record_query_add(created.get, "example.test", ARES_REC_TYPE_MX,
                                ARES_CLASS_IN) != ARES_SUCCESS ||
      ares_dns_record_rr_add(&mail, created.get, ARES_SECTION_ANSWER,
                             "example.test", ARES_REC_TYPE_MX, ARES_CLASS_IN,
                             300) != ARES_SUCCESS ||
      ares_dns_rr_set_u16(mail, ARES_RR_MX_PREFERENCE, 10) != ARES_SUCCESS ||
      ares_dns_rr_set_str(mail, ARES_RR_MX_EXCHANGE, "mail.example.test") !=
          ARES_SUCCESS ||
      ares_dns_write(created.get, &bytes, &length) != ARES_SUCCESS)
    return "nothing written";
  const std::vector<unsigned char> packet(bytes, bytes + length);
  ares_free_string(bytes);

  Record parsed;
  if (ares_dns_parse(&packet[0], packet.size(), 0, &parsed.get) != ARES_SUCCESS)
    return "nothing read";
  const ares_dns_rr_t *read =
      ares_dns_record_rr_get_const(parsed.get, ARES_SECTION_ANSWER, 0);
  if (read == NULL || static_cast<int>(ares_dns_rr_get_type(read)) != ns_t_mx)
    return "no mail server";
  std::ostringstream text;
  text << ares_dns_rr_get_u16(read, ARES_RR_MX_PREFERENCE) << ' '
       << ares_dns_rr_get_str(read, ARES_RR_MX_EXCHANGE);
  return text.str();
}

int main() {
  if (ares_library_init(ARES_LIB_INIT_ALL) != ARES_SUCCESS)
    return 1;
  const std::string result = round_trip();
  ares_library_cleanup();
  if (result != "10 mail.example.test") {
    std::cerr << "unexpected record: " << result << '\n';
    return 1;
  }
  return 0;
}
