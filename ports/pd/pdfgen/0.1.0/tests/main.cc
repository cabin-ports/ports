#include <pdfgen.h>

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

int main() {
    std::unique_ptr<pdf_doc, decltype(&pdf_destroy)> pdf(
        pdf_create(PDF_A4_WIDTH, PDF_A4_HEIGHT, nullptr), pdf_destroy);
    if (!pdf || !pdf_append_page(pdf.get()))
        return 1;

    const uint8_t ppm[] = "P6\n1 1\n255\n\0\x80\xff";
    if (pdf_add_text(pdf.get(), nullptr, "Cabin C++", 12, 50, 700, PDF_BLUE) != 0 ||
        pdf_add_image_data(pdf.get(), nullptr, 50, 600, 20, 20, ppm, sizeof ppm - 1) < 0)
        return 1;

    // MSVC's tmpfile() can require write access to the drive root.
    const char *dir = std::getenv("CABIN_PROFILE_DIR");
    if (!dir || !*dir)
        return 1;
    const std::string path = std::string(dir) + "/port-probe-pdfgen-cxx.tmp";
    FILE *file = std::fopen(path.c_str(), "w+bx");
    if (!file)
        return 1;

    char buffer[4096];
    const bool saved = pdf_save_file(pdf.get(), file) == 0 && !std::ferror(file) &&
                       std::fseek(file, 0, SEEK_SET) == 0;
    const size_t n = saved ? std::fread(buffer, 1, sizeof buffer, file) : 0;
    const bool complete = saved && std::feof(file) && !std::ferror(file);
    const int closed = std::fclose(file);
    const int removed = std::remove(path.c_str());
    if (!complete || closed != 0 || removed != 0)
        return 1;

    const std::string data(buffer, n);
    return data.find("%PDF-1.3") != 0 || data.find("/Count 1\r\n") == std::string::npos ||
           data.find("(Cabin C++) Tj") == std::string::npos ||
           data.find("/Subtype /Image") == std::string::npos ||
           data.find("\0\x80\xff", 0, 3) == std::string::npos ||
           data.find("%%EOF") == std::string::npos;
}
