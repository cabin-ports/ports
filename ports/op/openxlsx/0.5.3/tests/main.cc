#include <OpenXLSX.hpp>

#include <filesystem>
#include <random>
#include <string>

int main() {
    namespace fs = std::filesystem;
    const auto dir = "openxlsx-" + std::to_string(std::random_device{}());
    if (!fs::create_directory(dir)) return 1;

    const auto path = dir + "/\xE8\xA1\xA8.xlsx";
    OpenXLSX::XLDocument book;
    book.create(path, OpenXLSX::XLDoNotOverwrite);
    book.workbook().worksheet(1).cell("B3").value() = "x < y & z";
    book.save();
    book.close();

    OpenXLSX::XLDocument saved(path);
    const auto value = saved.workbook().worksheet(1).cell(3, 2).value().get<std::string>();
    saved.close();
    if (!fs::remove(fs::u8path(path)) || !fs::remove(dir)) return 2;
    return value == "x < y & z" ? 0 : 3;
}
