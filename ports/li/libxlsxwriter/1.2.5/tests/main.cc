#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <string>

#include "xlsxwriter.h"

namespace {

int failures = 0;

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK(" #cond  \
                      << ") failed\n";                                    \
            ++failures;                                                   \
        }                                                                 \
    } while (0)

// 1x1 RGB PNGs written for this test: one red pixel and one blue pixel.
const unsigned char kRedPng[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
    0x08, 0x02, 0x00, 0x00, 0x00, 0x90, 0x77, 0x53, 0xde, 0x00, 0x00, 0x00,
    0x0c, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xf8, 0xcf, 0xc0, 0x00,
    0x00, 0x03, 0x01, 0x01, 0x00, 0xf7, 0x03, 0x41, 0x43, 0x00, 0x00, 0x00,
    0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};
const unsigned char kBluePng[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
    0x08, 0x02, 0x00, 0x00, 0x00, 0x90, 0x77, 0x53, 0xde, 0x00, 0x00, 0x00,
    0x0c, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0x60, 0x60, 0xf8, 0x0f,
    0x00, 0x01, 0x03, 0x01, 0x00, 0x36, 0x74, 0x11, 0x40, 0x00, 0x00, 0x00,
    0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

// A 1x1 JPEG written for this test, cut after its frame header, the last part
// the library reads.
const unsigned char kJpeg[] = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01,
    0x01, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0xff, 0xc0, 0x00, 0x0b,
    0x08, 0x00, 0x01, 0x00, 0x01, 0x01, 0x01, 0x11, 0x00, 0xff, 0xd9,
};

unsigned read_le16(const std::string &data, std::size_t at) {
    return static_cast<unsigned char>(data[at]) |
           (static_cast<unsigned>(static_cast<unsigned char>(data[at + 1]))
            << 8);
}

bool contains(const std::string &data, const char *text) {
    return data.find(text) != std::string::npos;
}

}  // namespace

int main() {
    const char *buffer = NULL;
    std::size_t buffer_size = 0;
    lxw_workbook_options options = {0, NULL, 0, &buffer, &buffer_size};

    // No file name: the workbook is written to a malloc()ed buffer.
    lxw_workbook *workbook = workbook_new_opt(NULL, &options);
    CHECK(workbook != NULL);
    if (!workbook)
        return 1;

    lxw_worksheet *worksheet = workbook_add_worksheet(workbook, NULL);
    CHECK(worksheet != NULL);
    if (!worksheet) {
        workbook_close(workbook);
        std::free(const_cast<char *>(buffer));
        return 1;
    }
    CHECK(workbook_get_worksheet_by_name(workbook, "Sheet1") == worksheet);

    lxw_format *bold = workbook_add_format(workbook);
    format_set_bold(bold);
    lxw_format *date = workbook_add_format(workbook);
    format_set_num_format(date, "yyyy-mm-dd");
    lxw_datetime datetime = {2026, 11, 24, 0, 0, 0.0};

    CHECK(worksheet_write_string(worksheet, 0, 0, "Total", bold) ==
          LXW_NO_ERROR);
    CHECK(worksheet_write_datetime(worksheet, 1, 0, &datetime, date) ==
          LXW_NO_ERROR);
    CHECK(worksheet_set_column(worksheet, 0, 0, 20, NULL) == LXW_NO_ERROR);
    CHECK(worksheet_merge_range(worksheet, 2, 0, 2, 3, "merged", bold) ==
          LXW_NO_ERROR);

    // Images are stored once per MD5 digest: three PNG inserts, two media parts.
    CHECK(worksheet_insert_image_buffer(worksheet, 4, 0, kRedPng,
                                        sizeof kRedPng) == LXW_NO_ERROR);
    CHECK(worksheet_insert_image_buffer(worksheet, 4, 2, kRedPng,
                                        sizeof kRedPng) == LXW_NO_ERROR);
    CHECK(worksheet_insert_image_buffer(worksheet, 4, 4, kBluePng,
                                        sizeof kBluePng) == LXW_NO_ERROR);
    // Built for the wrong byte order, the library finds no JPEG marker and
    // reports LXW_ERROR_IMAGE_DIMENSIONS.
    CHECK(worksheet_insert_image_buffer(worksheet, 4, 6, kJpeg,
                                        sizeof kJpeg) == LXW_NO_ERROR);

    CHECK(workbook_close(workbook) == LXW_NO_ERROR);
    CHECK(buffer != NULL);
    CHECK(buffer_size > 52);
    if (!buffer || buffer_size <= 52) {
        std::free(const_cast<char *>(buffer));
        return 1;
    }

    const std::string data(buffer, buffer_size);
    std::free(const_cast<char *>(buffer));

    CHECK(data.compare(0, 4, "PK\003\004") == 0);
    CHECK(data.compare(30, 19, "[Content_Types].xml") == 0);
    CHECK(contains(data, "xl/drawings/drawing1.xml"));
    CHECK(contains(data, "xl/media/image1.png"));
    CHECK(contains(data, "xl/media/image2.png"));
    CHECK(!contains(data, "xl/media/image3.png"));
    CHECK(contains(data, "xl/media/image3.jpeg"));

    // End of central directory record: sixteen parts, no archive comment.
    const std::size_t eocd = data.size() - 22;
    CHECK(data.compare(eocd, 4, "PK\005\006") == 0);
    CHECK(read_le16(data, eocd + 10) == 16);

    if (failures) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "libxlsxwriter C++ consumer: all checks passed\n";
    return 0;
}
