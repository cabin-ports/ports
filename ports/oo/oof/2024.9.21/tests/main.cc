#define OOF_IMPL
#include <oof.h>

#include <string>

int main() {
  if (std::string(oof::reset_formatting()) != "\x1b[0m") return 1;
  if (std::string(oof::fg_color({7, 42, 255})) != "\x1b[38;2;7;42;255m") return 2;
  if (std::string(oof::bg_color(123)) != "\x1b[48;5;123m") return 3;
  if (std::string(oof::position(2, 10)) != "\x1b[3;11H") return 4;
  if (std::string(oof::move_left(4)) != "\x1b[4D") return 5;
  if (std::string(oof::store_position()) != "\x1b" "7") return 6;
  if (std::string(oof::load_position()) != "\x1b" "8") return 7;
}
