#include <openzl/cpp/CCtx.hpp>
#include <openzl/cpp/Codecs.hpp>
#include <openzl/cpp/Compressor.hpp>
#include <openzl/cpp/DCtx.hpp>
#include <openzl/cpp/FrameInfo.hpp>
#include <openzl/zl_version.h>

#include <string>

int main()
{
    std::string input;
    for (int i = 0; i < 200; ++i)
        input += "tracing an OpenZL frame\n";

    openzl::Compressor compressor;
    compressor.setParameter(openzl::CParam::FormatVersion, ZL_MAX_FORMAT_VERSION);
    compressor.selectStartingGraph(openzl::graphs::Zstd(4)(compressor));

    openzl::CCtx encoder;
    encoder.refCompressor(compressor);
    encoder.writeTraces(true);
    const auto frame = encoder.compressSerial(input);
    if (frame.size() >= input.size() || encoder.getLatestTrace().first.empty())
        return 1;

    const openzl::FrameInfo info(frame);
    if (info.formatVersion() != ZL_MAX_FORMAT_VERSION || info.numOutputs() != 1 ||
        info.outputContentSize(0) != input.size())
        return 1;

    openzl::DCtx decoder;
    return decoder.decompressSerial(frame) != input;
}
