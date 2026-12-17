#include <pdfgen.h>

#include <stdio.h>
#include <string.h>

static int check_document(FILE *file) {
    struct pdf_doc *pdf = pdf_create(PDF_LETTER_WIDTH, PDF_LETTER_HEIGHT, NULL);
    if (!pdf)
        return 0;
    struct pdf_object *page = pdf_append_page(pdf);
    int saved = page &&
                pdf_add_text(pdf, page, "Cabin (C)", 12, 50, 700, PDF_BLACK) == 0 &&
                pdf_save_file(pdf, file) == 0;
    pdf_destroy(pdf);
    if (!saved || ferror(file) || fseek(file, 0, SEEK_SET) != 0)
        return 0;

    char data[4096];
    size_t n = fread(data, 1, sizeof data - 1, file);
    data[n] = '\0';
    return feof(file) && !ferror(file) && strncmp(data, "%PDF-1.3", 8) == 0 &&
           strstr(data, "/Count 1\r\n") && strstr(data, "/Type /Page\r\n") &&
           strstr(data, "/BaseFont /Times-Roman") &&
           strstr(data, "(Cabin \\(C\\)) Tj") && strstr(data, "%%EOF");
}

int main(void) {
    FILE *file = tmpfile();
    if (!file)
        return 1;
    int ok = check_document(file);
    return fclose(file) != 0 || !ok;
}
