#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xlsxwriter.h"

static int failures = 0;

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__,      \
                    __LINE__, #cond);                                   \
            failures++;                                                 \
        }                                                               \
    } while (0)

static unsigned read_le16(const unsigned char *p)
{
    return (unsigned) p[0] | ((unsigned) p[1] << 8);
}

static unsigned long read_le32(const unsigned char *p)
{
    return (unsigned long) read_le16(p) |
           ((unsigned long) read_le16(p + 2) << 16);
}

static int contains(const unsigned char *data, size_t size, const char *text)
{
    size_t len = strlen(text);
    size_t i;
    for (i = 0; i + len <= size; i++)
        if (memcmp(data + i, text, len) == 0)
            return 1;
    return 0;
}

static void check_utility(void)
{
    char cell[LXW_MAX_CELL_NAME_LENGTH];
    char range[LXW_MAX_CELL_RANGE_LENGTH];
    lxw_datetime datetime = { 2013, 2, 28, 12, 0, 0.0 };

    CHECK(strcmp(lxw_version(), "1.2.5") == 0);
    CHECK(lxw_version_id() == 125);

    lxw_rowcol_to_cell(cell, 0, 0);
    CHECK(strcmp(cell, "A1") == 0);
    lxw_rowcol_to_cell(cell, 9, 27);
    CHECK(strcmp(cell, "AB10") == 0);
    lxw_rowcol_to_cell(cell, LXW_ROW_MAX - 1, LXW_COL_MAX - 1);
    CHECK(strcmp(cell, "XFD1048576") == 0);
    lxw_rowcol_to_range(range, 0, 0, 9, 2);
    CHECK(strcmp(range, "A1:C10") == 0);

    CHECK(lxw_name_to_row("C7") == 6);
    CHECK(lxw_name_to_col("AA1") == 26);
    CHECK(lxw_name_to_col("XFD1") == 16383);

    /* 2013-02-28 12:00 is serial day 41333 plus half a day. */
    CHECK(lxw_datetime_to_excel_datetime(&datetime) == 41333.5);

    CHECK(strcmp(lxw_strerror(LXW_ERROR_WORKSHEET_INDEX_OUT_OF_RANGE),
                 "Worksheet row or column index out of range.") == 0);
}

static void check_workbook(void)
{
    const char *dir = getenv("TMPDIR");
    char path[1024];
    lxw_workbook *workbook;
    lxw_worksheet *worksheet;
    FILE *file;
    unsigned char *data;
    long size;
    const unsigned char *eocd;

    if (!dir || !*dir)
        dir = getenv("TEMP");
    if (!dir || !*dir)
        dir = ".";
    if (strlen(dir) + 64 > sizeof(path)) {
        CHECK(!"temporary directory path too long");
        return;
    }
    sprintf(path, "%s/cabin-libxlsxwriter-c.xlsx", dir);

    workbook = workbook_new(path);
    CHECK(workbook != NULL);
    if (!workbook)
        return;

    worksheet = workbook_add_worksheet(workbook, "Data");
    CHECK(worksheet != NULL);
    if (!worksheet) {
        workbook_close(workbook);
        remove(path);
        return;
    }

    CHECK(workbook_validate_sheet_name(workbook, "Bad[Name]") ==
          LXW_ERROR_INVALID_SHEETNAME_CHARACTER);
    CHECK(workbook_validate_sheet_name(workbook, "data") ==
          LXW_ERROR_SHEETNAME_ALREADY_USED);

    CHECK(worksheet_write_string(worksheet, 0, 0, "hello", NULL) ==
          LXW_NO_ERROR);
    CHECK(worksheet_write_number(worksheet, 1, 0, 42.5, NULL) ==
          LXW_NO_ERROR);
    CHECK(worksheet_write_formula(worksheet, 2, 0, "=A2*2", NULL) ==
          LXW_NO_ERROR);
    CHECK(worksheet_write_number(worksheet, LXW_ROW_MAX, 0, 1.0, NULL) ==
          LXW_ERROR_WORKSHEET_INDEX_OUT_OF_RANGE);

    CHECK(workbook_close(workbook) == LXW_NO_ERROR);

    file = fopen(path, "rb");
    CHECK(file != NULL);
    if (!file)
        return;
    fseek(file, 0, SEEK_END);
    size = ftell(file);
    fseek(file, 0, SEEK_SET);
    CHECK(size > 52);
    data = size > 52 ? (unsigned char *) malloc((size_t) size) : NULL;
    if (data && fread(data, 1, (size_t) size, file) == (size_t) size) {
        /* The first local file header names [Content_Types].xml. */
        CHECK(memcmp(data, "PK\003\004", 4) == 0);
        CHECK(read_le16(data + 26) == 19);
        CHECK(memcmp(data + 30, "[Content_Types].xml", 19) == 0);
        CHECK(contains(data, (size_t) size, "xl/worksheets/sheet1.xml"));
        CHECK(contains(data, (size_t) size, "xl/sharedStrings.xml"));

        /* The end of central directory record, with no archive comment,
         * closes the file and lists the ten parts of this workbook. */
        eocd = data + size - 22;
        CHECK(memcmp(eocd, "PK\005\006", 4) == 0);
        CHECK(read_le16(eocd + 8) == 10);
        CHECK(read_le16(eocd + 10) == 10);
        CHECK(read_le32(eocd + 12) + read_le32(eocd + 16) ==
              (unsigned long) size - 22);
    }
    else {
        CHECK(!"could not read the workbook");
    }
    free(data);
    fclose(file);
    CHECK(remove(path) == 0);
}

int main(void)
{
    check_utility();
    check_workbook();
    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    puts("libxlsxwriter C consumer: all checks passed");
    return 0;
}
