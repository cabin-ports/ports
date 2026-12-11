/* lfreist-hwinfo for Cabin: writes pci.ids.h, the PCI ID database
 * data/pci.ids as the byte array that src/PCIMapper.cpp includes, in the
 * form upstream's data/embed.cmake generates it. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>

static void fail(const char *what, const char *path) {
    fprintf(stderr, "lfreist-hwinfo: cannot %s %s\n", what, path);
    exit(1);
}

static const char *need(const char *name) {
    const char *value = getenv(name);
    if (!value || !*value) fail("read the variable", name);
    return value;
}

int main(void) {
    const char *out = need("CABIN_OUT_DIR"), *result_path = need("CABIN_RESULT_FILE");
    char input[4096], output[4096];
    unsigned long size = 0;
    FILE *in, *header, *result;
    int c;
    snprintf(input, sizeof input, "%s/data/pci.ids", need("CABIN_MANIFEST_DIR"));
    snprintf(output, sizeof output, "%s/pci.ids.h", out);
    if (!(in = fopen(input, "rb"))) fail("read", input);
    if (!(header = fopen(output, "wb"))) fail("write", output);
    fputs("const unsigned char pci_ids[] = {", header);
    while ((c = getc(in)) != EOF) fprintf(header, size++ ? ",0x%02x" : "0x%02x", c);
    if (ferror(in)) fail("read", input);
    fclose(in);
    fprintf(header, "};\nconst unsigned int pci_ids_size = %lu;\n", size);
    if (fclose(header) != 0) fail("write", output);
    if (!(result = fopen(result_path, "w"))) fail("write", result_path);
    fprintf(result, "include-dir hwinfo %s\nrerun-if-changed %s\n", out, input);
    return fclose(result) != 0;
}
