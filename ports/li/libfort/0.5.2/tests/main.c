/* Tables built with the C API render to the exact text: a header row, then a
 * header cell spanning three columns over a right-aligned column. */
#include <fort.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char *what)
{
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static void check_str(const char *got, const char *want, const char *what)
{
    if (got == NULL || strcmp(got, want) != 0) {
        fprintf(stderr, "FAIL: %s\n--- got\n%s--- want\n%s", what,
                got ? got : "(null)\n", want);
        ++failures;
    }
}

static void basic_table(void)
{
    ft_table_t *t = ft_create_table();
    check(t != NULL, "create");
    check(ft_set_cell_prop(t, 0, FT_ANY_COLUMN, FT_CPROP_ROW_TYPE, FT_ROW_HEADER) == FT_SUCCESS,
          "header row type");
    check(ft_write_ln(t, "N", "Driver", "Time", "Avg Speed") == FT_SUCCESS, "write header");
    check(ft_write_ln(t, "1", "Ricciardo", "1:25.945", "47.362") == FT_SUCCESS, "write row 1");
    check(ft_write_ln(t, "2", "Hamilton", "1:26.373", "35.02") == FT_SUCCESS, "write row 2");
    check(ft_write_ln(t, "3", "Verstappen", "1:26.469", "29.78") == FT_SUCCESS, "write row 3");
    check(ft_row_count(t) == 4, "row count");
    check(ft_col_count(t) == 4, "column count");
    check_str(ft_to_string(t),
              "+---+------------+----------+-----------+\n"
              "| N | Driver     | Time     | Avg Speed |\n"
              "+---+------------+----------+-----------+\n"
              "| 1 | Ricciardo  | 1:25.945 | 47.362    |\n"
              "| 2 | Hamilton   | 1:26.373 | 35.02     |\n"
              "| 3 | Verstappen | 1:26.469 | 29.78     |\n"
              "+---+------------+----------+-----------+\n",
              "basic table");
    ft_destroy_table(t);
}

static void span_and_alignment(void)
{
    ft_table_t *t = ft_create_table();
    check(t != NULL, "create");
    check(ft_set_cell_span(t, 0, 0, 3) == FT_SUCCESS, "span");
    check(ft_set_cell_prop(t, 0, FT_ANY_COLUMN, FT_CPROP_ROW_TYPE, FT_ROW_HEADER) == FT_SUCCESS,
          "header row type");
    check(ft_write_ln(t, "Results", "", "") == FT_SUCCESS, "write header");
    check(ft_write_ln(t, "1", "Ricciardo", "47.362") == FT_SUCCESS, "write row 1");
    check(ft_write_ln(t, "2", "Hamilton", "35.02") == FT_SUCCESS, "write row 2");
    check(ft_set_cell_prop(t, 1, 2, FT_CPROP_TEXT_ALIGN, FT_ALIGNED_RIGHT) == FT_SUCCESS, "align 1");
    check(ft_set_cell_prop(t, 2, 2, FT_CPROP_TEXT_ALIGN, FT_ALIGNED_RIGHT) == FT_SUCCESS, "align 2");
    check_str(ft_to_string(t),
              "+------------------------+\n"
              "| Results                |\n"
              "+---+-----------+--------+\n"
              "| 1 | Ricciardo | 47.362 |\n"
              "| 2 | Hamilton  |  35.02 |\n"
              "+---+-----------+--------+\n",
              "span and alignment");
    ft_destroy_table(t);
}

int main(void)
{
    basic_table();
    span_and_alignment();
    return failures != 0;
}
