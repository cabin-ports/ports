#include <oatpp-zlib/Processor.hpp>
#include <oatpp-zlib/EncoderProvider.hpp>
#include <oatpp/core/base/Environment.hpp>

#include <string>

using oatpp::data::buffer::InlineReadData;
using oatpp::data::buffer::Processor;

// Both streams fit in one buffer, so each processor flushes once at EOF.
static std::string process(Processor& processor, std::string input) {
  InlineReadData in(&input[0], input.size()), out;
  if (processor.iterate(in, out) != Processor::PROVIDE_DATA_IN || in.bytesLeft != 0)
    return {};

  in.set(nullptr, 0);
  if (processor.iterate(in, out) != Processor::FLUSH_DATA_OUT ||
      !out.currBufferPtr || out.bytesLeft <= 0)
    return {};

  std::string result(static_cast<const char*>(out.currBufferPtr), out.bytesLeft);
  out.setEof();
  if (processor.iterate(in, out) != Processor::FINISHED)
    return {};
  return result;
}

static bool roundTrip(Processor& encoder, Processor& decoder, const std::string& header) {
  std::string input(512, 'a');
  input[1] = '\0';
  input.back() = '\xff';
  const auto packed = process(encoder, input);
  return packed.size() < input.size() && packed.compare(0, header.size(), header) == 0 &&
         process(decoder, packed) == input;
}

static int test() {
  using namespace oatpp::zlib;
  DeflateEncoder encoder;
  DeflateDecoder decoder;
  if (!roundTrip(encoder, decoder, "\x78\x9c"))
    return 1;

  auto gzipEncoder = GzipEncoderProvider().getProcessor();
  auto gzipDecoder = GzipDecoderProvider().getProcessor();
  if (!gzipEncoder || !gzipDecoder || !roundTrip(*gzipEncoder, *gzipDecoder, "\x1f\x8b\x08"))
    return 2;
  return 0;
}

int main() {
  oatpp::base::Environment::init();
  int result = test();
  oatpp::base::Environment::destroy();
  return result;
}
