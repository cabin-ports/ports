/* Measures what the vendored static OpenSSL does by default: the paths it
 * was built with, certificate verification with the default store, the
 * SSL_CERT_FILE override, and what a configuration file can make it do. */
#include <openssl/bio.h>
#include <openssl/conf.h>
#include <openssl/crypto.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/provider.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static X509 *make_cert(EVP_PKEY *key, const char *cn, X509 *issuer, EVP_PKEY *issuer_key, int ca) {
    X509 *cert = X509_new();
    X509_NAME *name = X509_NAME_new();
    X509V3_CTX ctx;
    X509_EXTENSION *ext;
    X509_set_version(cert, 2);
    ASN1_INTEGER_set(X509_get_serialNumber(cert), ca ? 1 : 2);
    X509_gmtime_adj(X509_getm_notBefore(cert), -60);
    X509_gmtime_adj(X509_getm_notAfter(cert), 3600);
    X509_set_pubkey(cert, key);
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, (const unsigned char *)cn, -1, -1, 0);
    X509_set_subject_name(cert, name);
    X509_set_issuer_name(cert, issuer ? X509_get_subject_name(issuer) : name);
    X509V3_set_ctx(&ctx, issuer ? issuer : cert, cert, NULL, NULL, 0);
    ext = X509V3_EXT_conf_nid(NULL, &ctx, NID_basic_constraints, ca ? "critical,CA:TRUE" : "CA:FALSE");
    X509_add_ext(cert, ext, -1);
    X509_EXTENSION_free(ext);
    if (!ca) {
        ext = X509V3_EXT_conf_nid(NULL, &ctx, NID_subject_alt_name, "DNS:localhost");
        X509_add_ext(cert, ext, -1);
        X509_EXTENSION_free(ext);
    }
    X509_sign(cert, issuer_key, EVP_sha256());
    X509_NAME_free(name);
    return cert;
}

/* A TLS 1.3 handshake in this process; returns the client's verify result, or -1. */
static long handshake(SSL_CTX *server_ctx, SSL_CTX *client_ctx, int *done) {
    SSL *server = SSL_new(server_ctx), *client = SSL_new(client_ctx);
    BIO *a = NULL, *b = NULL;
    long result;
    int i, c = 0, s = 0;
    BIO_new_bio_pair(&a, 0, &b, 0);
    SSL_set_bio(server, a, a);
    SSL_set_bio(client, b, b);
    SSL_set_accept_state(server);
    SSL_set_connect_state(client);
    SSL_set1_host(client, "localhost");
    for (i = 0; i < 20 && !(c == 1 && s == 1); i++) {
        if (c != 1) c = SSL_do_handshake(client);
        if (s != 1) s = SSL_do_handshake(server);
        if (c != 1 && SSL_get_error(client, c) != SSL_ERROR_WANT_READ) break;
        if (s != 1 && SSL_get_error(server, s) != SSL_ERROR_WANT_READ) break;
    }
    *done = c == 1 && s == 1;
    result = SSL_get_verify_result(client);
    SSL_free(server);
    SSL_free(client);
    return result;
}

static void verify(const char *label, EVP_PKEY *leaf_key, X509 *leaf) {
    SSL_CTX *server_ctx = SSL_CTX_new(TLS_server_method());
    SSL_CTX *client_ctx = SSL_CTX_new(TLS_client_method());
    int done = 0, paths;
    long result;
    SSL_CTX_use_certificate(server_ctx, leaf);
    SSL_CTX_use_PrivateKey(server_ctx, leaf_key);
    paths = SSL_CTX_set_default_verify_paths(client_ctx);
    SSL_CTX_set_verify(client_ctx, SSL_VERIFY_PEER, NULL);
    result = handshake(server_ctx, client_ctx, &done);
    printf("%s: set_default_verify_paths=%d handshake=%s verify_result=%ld (%s)\n", label, paths,
           done ? "completed" : "refused", result, X509_verify_cert_error_string(result));
    ERR_clear_error();
    SSL_CTX_free(server_ctx);
    SSL_CTX_free(client_ctx);
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "paths";
    if (!strcmp(mode, "paths")) {
        char *conf = CONF_get1_default_config_file();
        printf("version: %s\n", OpenSSL_version(OPENSSL_VERSION));
        printf("%s\n", OpenSSL_version(OPENSSL_DIR));
        printf("%s\n", OpenSSL_version(OPENSSL_MODULES_DIR));
        printf("%s\n", OpenSSL_version(OPENSSL_BUILT_ON));
        printf("%s\n", OpenSSL_version(OPENSSL_CFLAGS));
        printf("default config file: %s\n", conf);
        printf("default cert file: %s (env %s)\n", X509_get_default_cert_file(), X509_get_default_cert_file_env());
        printf("default cert dir: %s (env %s)\n", X509_get_default_cert_dir(), X509_get_default_cert_dir_env());
        OPENSSL_free(conf);
        return 0;
    }
    if (!strcmp(mode, "verify")) {
        /* argv[2]: where to write the CA certificate. */
        EVP_PKEY *ca_key = EVP_EC_gen("P-256"), *leaf_key = EVP_EC_gen("P-256");
        X509 *ca = make_cert(ca_key, "measure CA", NULL, ca_key, 1);
        X509 *leaf = make_cert(leaf_key, "localhost", ca, ca_key, 0);
        FILE *file = fopen(argv[2], "w");
        PEM_write_X509(file, ca);
        fclose(file);
        verify("default store", leaf_key, leaf);
        setenv("SSL_CERT_FILE", argv[2], 1);
        verify("SSL_CERT_FILE names the CA", leaf_key, leaf);
        return 0;
    }
    if (!strcmp(mode, "config")) {
        /* Nothing here asks for a configuration file: what is read, is read by default. */
        SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
        printf("min protocol: 0x%x (TLS 1.3 is 0x%x; 0 is the library's own default)\n",
               (unsigned)SSL_CTX_get_min_proto_version(ctx), (unsigned)TLS1_3_VERSION);
        printf("provider `marker` available: %d\n", OSSL_PROVIDER_available(NULL, "marker"));
        printf("provider `default` available: %d\n", OSSL_PROVIDER_available(NULL, "default"));
        ERR_print_errors_fp(stdout);
        SSL_CTX_free(ctx);
        return 0;
    }
    return 2;
}
