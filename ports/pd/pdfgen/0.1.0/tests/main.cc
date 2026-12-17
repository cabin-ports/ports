#include <pdfgen.h>

#include <cstdio>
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

    std::unique_ptr<FILE, decltype(&std::fclose)> file(std::tmpfile(), std::fclose);
    if (!file || pdf_save_file(pdf.get(), file.get()) != 0 ||
        std::ferror(file.get()) || std::fseek(file.get(), 0, SEEK_SET) != 0)
        return 1;

    char buffer[4096];
    const std::string data(buffer, std::fread(buffer, 1, sizeof buffer, file.get()));
    return !std::feof(file.get()) || std::ferror(file.get()) ||
           data.find("%PDF-1.3") != 0 || data.find("/Count 1\r\n") == std::string::npos ||
           data.find("(Cabin C++) Tj") == std::string::npos ||
           data.find("/Subtype /Image") == std::string::npos ||
           data.find("\0\x80\xff", 0, 3) == std::string::npos ||
           data.find("%%EOF") == std::string::npos;
}
