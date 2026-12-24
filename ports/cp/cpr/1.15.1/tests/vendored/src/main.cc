#include <cpr/cpr.h>

#include <curl/curl.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>

#include <iostream>
#include <memory>
#include <string>

// A new self-signed certificate in PEM form.
static std::string certificate() {
  const std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(
      EVP_EC_gen("P-256"), EVP_PKEY_free);
  const std::unique_ptr<X509, decltype(&X509_free)> cert(X509_new(), X509_free);
  const std::unique_ptr<BIO, decltype(&BIO_free)> out(BIO_new(BIO_s_mem()),
                                                      BIO_free);
  X509_gmtime_adj(X509_getm_notBefore(cert.get()), 0);
  X509_gmtime_adj(X509_getm_notAfter(cert.get()), 3600);
  X509_set_pubkey(cert.get(), key.get());
  if (!X509_sign(cert.get(), key.get(), EVP_sha256()) ||
      !PEM_write_bio_X509(out.get(), cert.get()))
    return std::string();
  char *data = nullptr;
  const long length = BIO_get_mem_data(out.get(), &data);
  return std::string(data, static_cast<std::size_t>(length));
}

int main() {
  // cpr adds the certificates of a buffer to the store curl verifies with.
  const std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> context(
      SSL_CTX_new(TLS_client_method()), SSL_CTX_free);
  std::string pem = certificate();
  const CURLcode loaded = cpr::sslctx_function_load_ca_cert_from_buffer(
      nullptr, context.get(), pem.data());
  STACK_OF(X509) *const stored =
      X509_STORE_get1_all_certs(SSL_CTX_get_cert_store(context.get()));
  const int count = sk_X509_num(stored);
  sk_X509_pop_free(stored, X509_free);
  if (loaded != CURLE_OK || count != 1) {
    std::cerr << "loaded " << count << " certificates, result " << loaded
              << '\n';
    return 1;
  }

  const std::string version = curl_version_info(CURLVERSION_NOW)->ssl_version;
  if (version != "OpenSSL/4.1.1" || OPENSSL_version_major() != 4) {
    std::cerr << "cpr with " << version << '\n';
    return 1;
  }
  return 0;
}
