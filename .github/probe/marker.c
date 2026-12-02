/* A provider module that only announces that its code ran. */
#include <openssl/core.h>
#include <openssl/core_dispatch.h>
#include <stdio.h>

static const OSSL_ALGORITHM *query(void *provctx, int operation, int *no_cache) {
    (void)provctx;
    (void)operation;
    *no_cache = 0;
    return NULL;
}
static void teardown(void *provctx) { (void)provctx; }
static const OSSL_DISPATCH functions[] = {
    {OSSL_FUNC_PROVIDER_QUERY_OPERATION, (void (*)(void))query},
    {OSSL_FUNC_PROVIDER_TEARDOWN, (void (*)(void))teardown},
    OSSL_DISPATCH_END,
};
int OSSL_provider_init(const OSSL_CORE_HANDLE *handle, const OSSL_DISPATCH *in, const OSSL_DISPATCH **out,
                       void **provctx) {
    (void)in;
    fputs("MARKER: a module named by the configuration file ran inside the program\n", stdout);
    *out = functions;
    *provctx = (void *)handle;
    return 1;
}
