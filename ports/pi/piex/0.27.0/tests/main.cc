#include <src/piex.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

struct DngStream : piex::StreamInterface {
  piex::Error GetData(std::size_t offset, std::size_t length,
                      std::uint8_t* data) override {
    // Little-endian TIFF directory padded to the RAW detector's read size.
    static const std::uint8_t bytes[10000] = {
        'I', 'I', 42, 0, 8, 0, 0, 0, 3, 0,
        0x12, 0x01, 3, 0, 1, 0, 0, 0, 6, 0, 0, 0,              // Orientation
        0x12, 0xc6, 1, 0, 4, 0, 0, 0, 1, 4, 0, 0,              // DNGVersion
        0x20, 0xc6, 3, 0, 2, 0, 0, 0, 0xa0, 0x0f, 0xb8, 0x0b,  // DefaultCropSize
    };
    if (offset > sizeof bytes || length > sizeof bytes - offset)
      return piex::kFail;
    std::memcpy(data, bytes + offset, length);
    return piex::kOk;
  }
};

int main() {
  DngStream stream;
  piex::PreviewImageData image{};
  auto type = piex::image_type_recognition::kNonRawImage;
  if (piex::GetPreviewImageData(&stream, &image, &type) != piex::kOk ||
      type != piex::image_type_recognition::kDngImage)
    return 1;
  if (image.full_width != 4000 || image.full_height != 3000 ||
      image.exif_orientation != 6)
    return 2;
}
