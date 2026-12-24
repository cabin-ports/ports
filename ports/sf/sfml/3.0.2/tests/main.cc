#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <SFML/Network.hpp>
#include <SFML/OpenGL.hpp>

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#ifdef __APPLE__
#include <objc/runtime.h>
#endif

// No check opens a window, a graphics context, an audio device, or a socket:
// CI has no display.  Any argument opens a window.
namespace {

int failures = 0;

void expect(bool condition, const char *what) {
  if (!condition) {
    std::cerr << "failed: " << what << '\n';
    ++failures;
  }
}

void system() {
  const std::string utf8 = "na\xc3\xafve \xf0\x9f\x8e\xae";
  const sf::String text = sf::String::fromUtf8(utf8.begin(), utf8.end());
  const auto back = text.toUtf8();
  expect(text.getSize() == 7 && text[6] == U'\U0001F3AE', "UTF-8 is decoded");
  expect(std::string(back.begin(), back.end()) == utf8, "UTF-8 is encoded");

  sf::MemoryInputStream stream(utf8.data(), utf8.size());
  char bytes[4] = {};
  expect(stream.seek(2) == 2u && stream.read(bytes, 2) == 2u &&
             std::string_view(bytes) == "\xc3\xaf",
         "a memory stream is read");
}

void network() {
  sf::Packet packet;
  packet << std::uint16_t{0x1234} << std::string("ping") << 1.5f;
  const auto *data = static_cast<const std::uint8_t *>(packet.getData());
  expect(packet.getDataSize() == 14 && data[0] == 0x12 && data[1] == 0x34,
         "a packet uses network byte order");
  std::uint16_t number = 0;
  std::string word;
  float fraction = 0;
  packet >> number >> word >> fraction;
  expect(packet && packet.endOfPacket() && number == 0x1234 && word == "ping" &&
             fraction == 1.5f,
         "a packet is read");
  expect(!(packet >> number), "a packet ends");
  const auto address = sf::IpAddress::resolve("192.0.2.7");
  expect(address && address->toInteger() == 0xc0000207, "an address is parsed");
}

void image() {
  sf::Image image(sf::Vector2u(61, 47));
  for (unsigned y = 0; y < 47; ++y)
    for (unsigned x = 0; x < 61; ++x)
      image.setPixel({x, y}, sf::Color(static_cast<std::uint8_t>(x * 4),
                                       static_cast<std::uint8_t>(y * 5),
                                       static_cast<std::uint8_t>(x * y),
                                       static_cast<std::uint8_t>(255 - x - y)));
  const auto png = image.saveToMemory("png");
  expect(png && png->size() > 8 && (*png)[1] == 'P', "a PNG is written");
  sf::Image copy;
  expect(png && copy.loadFromMemory(png->data(), png->size()) &&
             copy.getSize() == image.getSize(),
         "a PNG is read");
  bool same = copy.getSize() == image.getSize();
  for (unsigned i = 0; same && i < 61 * 47 * 4; ++i)
    same = copy.getPixelsPtr()[i] == image.getPixelsPtr()[i];
  expect(same, "a PNG keeps every pixel");
}

// A bitmap font with the one glyph "A".
constexpr std::string_view font_file = R"(STARTFONT 2.1
FONT -cabin-Consumer-Medium-R-Normal--8-80-75-75-C-80-ISO10646-1
SIZE 8 75 75
FONTBOUNDINGBOX 8 8 0 0
STARTPROPERTIES 6
FAMILY_NAME "Consumer"
PIXEL_SIZE 8
FONT_ASCENT 8
FONT_DESCENT 0
CHARSET_REGISTRY "ISO10646"
CHARSET_ENCODING "1"
ENDPROPERTIES
CHARS 1
STARTCHAR A
ENCODING 65
SWIDTH 1000 0
DWIDTH 8 0
BBX 8 8 0 0
BITMAP
18
24
42
42
7E
42
42
00
ENDCHAR
ENDFONT
)";

void graphics() {
  sf::Font font;
  expect(font.openFromMemory(font_file.data(), font_file.size()) &&
             font.getInfo().family == "Consumer" && font.hasGlyph(U'A') &&
             !font.hasGlyph(U'B'),
         "FreeType reads a font");

  sf::RectangleShape shape({10, 20});
  shape.setOrigin({5, 10});
  shape.setPosition({100, 50});
  shape.setRotation(sf::degrees(90));
  const sf::FloatRect bounds = shape.getGlobalBounds();
  expect(std::abs(bounds.position.x - 90) < 1e-3f &&
             std::abs(bounds.position.y - 45) < 1e-3f &&
             std::abs(bounds.size.x - 20) < 1e-3f &&
             std::abs(bounds.size.y - 10) < 1e-3f,
         "a shape is transformed");
}

void audio(const char *extension, double tolerance) {
  constexpr unsigned rate = 44100;
  std::vector<std::int16_t> samples(rate / 2);
  for (std::size_t i = 0; i < samples.size(); ++i)
    samples[i] = static_cast<std::int16_t>(
        8000 *
        std::sin(2 * 3.141592653589793 * 440 * static_cast<double>(i) / rate));
  const auto path = std::filesystem::temp_directory_path() /
                    (std::string("cabin-sfml-consumer.") + extension);
  const std::vector<sf::SoundChannel> mono{sf::SoundChannel::Mono};
  {
    sf::OutputSoundFile output;
    if (!output.openFromFile(path, rate, 1, mono)) {
      expect(false, extension);
      return;
    }
    output.write(samples.data(), samples.size());
  }
  std::vector<std::int16_t> copy(samples.size());
  std::uint64_t count = 0;
  {
    sf::InputSoundFile input;
    if (input.openFromFile(path) && input.getSampleRate() == rate &&
        input.getChannelCount() == 1)
      while (const std::uint64_t read =
                 input.read(copy.data() + count, copy.size() - count))
        count += read;
  }
  std::error_code ignored;
  std::filesystem::remove(path, ignored);
  double error = 0;
  for (std::size_t i = 0; i < samples.size(); ++i)
    error += std::abs(double{0} + samples[i] - copy[i]);
  error /= static_cast<double>(samples.size());
  if (count != samples.size() || error > tolerance) {
    std::cerr << extension << ": " << count << " samples, mean error " << error
              << '\n';
    ++failures;
  }
}

void event() {
  const sf::Event event = sf::Event::KeyPressed{sf::Keyboard::Key::A};
  const auto *key = event.getIf<sf::Event::KeyPressed>();
  expect(key && key->code == sf::Keyboard::Key::A &&
             !event.is<sf::Event::Closed>(),
         "an event holds a key");
#ifdef __APPLE__
  // The Objective-C categories a static link can lose.
  const Class view = objc_getClass("SFOpenGLView");
  const Class picture = objc_getClass("NSImage");
  expect(view && class_getInstanceMethod(
                     view, sel_registerName("cursorPositionFromEvent:")),
         "the mouse category is linked");
  expect(view &&
             class_getInstanceMethod(view, sel_registerName("enableKeyRepeat")),
         "the keyboard category is linked");
  expect(picture && class_getClassMethod(
                        picture, sel_registerName("imageWithRawData:andSize:")),
         "the image category is linked");
#endif
}

void window() {
  sf::RenderWindow window(sf::VideoMode({64, 64}), "SFML");
  expect(window.isOpen() && window.setActive(), "a window opens");
  glClearColor(1, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  std::uint8_t pixel[4] = {};
  glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
  expect(pixel[0] == 255 && pixel[1] == 0, "a window is drawn to");
  window.display();
}

} // namespace

int main(int argc, char **) {
  system();
  network();
  image();
  graphics();
  audio("wav", 0);
  audio("flac", 0);
  audio("ogg", 200);
  event();
  if (argc > 1)
    window();
  return failures != 0;
}
