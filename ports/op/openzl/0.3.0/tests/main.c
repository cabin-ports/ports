#include <openzl/openzl.h>
#include <openzl/zl_decompress.h>

#include <string.h>

static int round_trip(ZL_Compressor *compressor, ZL_CCtx *ctx)
{
    unsigned char input[4096], output[sizeof input];
    unsigned char frame[ZL_COMPRESSBOUND(sizeof input)];
    for (size_t i = 0; i < sizeof input; ++i)
        input[i] = (unsigned char)(i % 61);

    // Version 23 is the first wire format with LZ4.
    if (ZL_isError(ZL_Compressor_setParameter(
            compressor, ZL_CParam_formatVersion, 23)) ||
        ZL_isError(ZL_Compressor_selectStartingGraphID(compressor, ZL_GRAPH_LZ4)) ||
        ZL_isError(ZL_CCtx_refCompressor(ctx, compressor)))
        return 1;

    ZL_Report encoded = ZL_CCtx_compress(ctx, frame, sizeof frame, input, sizeof input);
    if (ZL_isError(encoded) || ZL_validResult(encoded) >= sizeof input)
        return 1;
    size_t size = ZL_validResult(encoded);
    ZL_Report version = ZL_getFormatVersionFromFrame(frame, size);
    if (ZL_isError(version) || ZL_validResult(version) != 23)
        return 1;

    if (!ZL_isError(ZL_decompress(output, sizeof output - 1, frame, size)))
        return 1;
    ZL_Report decoded = ZL_decompress(output, sizeof output, frame, size);
    return ZL_isError(decoded) || ZL_validResult(decoded) != sizeof input ||
           memcmp(input, output, sizeof input) != 0;
}

int main(void)
{
    ZL_Compressor *compressor = ZL_Compressor_create();
    ZL_CCtx *ctx = ZL_CCtx_create();
    int failed = !compressor || !ctx || round_trip(compressor, ctx);
    ZL_CCtx_free(ctx);
    ZL_Compressor_free(compressor);
    return failed;
}
