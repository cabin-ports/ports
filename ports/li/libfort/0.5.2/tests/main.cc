// Tables built with the C++ wrappers render to the exact text, and a copy or
// move keeps the stream formatting state of its source.
#include <fort.hpp>

#include <iomanip>
#include <iostream>
#include <string>
#include <utility>

static int failures = 0;

static void check_str(const std::string &got, const std::string &want, const char *what)
{
    if (got != want) {
        std::cerr << "FAIL: " << what << "\n--- got\n" << got << "--- want\n" << want;
        ++failures;
    }
}

static void basic_table()
{
    fort::char_table table;
    table << fort::header << "N" << "Driver" << "Time" << "Avg Speed" << fort::endr
          << "1" << "Ricciardo" << "1:25.945" << "47.362" << fort::endr
          << "2" << "Hamilton" << "1:26.373" << "35.02" << fort::endr
          << "3" << "Verstappen" << "1:26.469" << "29.78" << fort::endr;
    check_str(table.to_string(),
              "+---+------------+----------+-----------+\n"
              "| N | Driver     | Time     | Avg Speed |\n"
              "+---+------------+----------+-----------+\n"
              "| 1 | Ricciardo  | 1:25.945 | 47.362    |\n"
              "| 2 | Hamilton   | 1:26.373 | 35.02     |\n"
              "| 3 | Verstappen | 1:26.469 | 29.78     |\n"
              "+---+------------+----------+-----------+\n",
              "basic table");
}

static void span_and_alignment()
{
    fort::char_table table;
    table[0][0].set_cell_span(3);
    table[0].set_cell_row_type(fort::row_type::header);
    table << "Results" << "" << "" << fort::endr
          << "1" << "Ricciardo" << "47.362" << fort::endr
          << "2" << "Hamilton" << "35.02" << fort::endr;
    table[1][2].set_cell_text_align(fort::text_align::right);
    table[2][2].set_cell_text_align(fort::text_align::right);
    check_str(table.to_string(),
              "+------------------------+\n"
              "| Results                |\n"
              "+---+-----------+--------+\n"
              "| 1 | Ricciardo | 47.362 |\n"
              "| 2 | Hamilton  |  35.02 |\n"
              "+---+-----------+--------+\n",
              "span and alignment");
}

// 0.5.2 copies and moves the stream formatting state with the table.
static void copy_and_move_formatting()
{
    fort::char_table source;
    source << std::hex << std::fixed << std::setprecision(2) << std::setfill('0') << std::setw(4);

    fort::char_table expected;
    expected.write("00ff", "1.25", "10");
    const std::string want = expected.to_string();

    fort::char_table copied(source);
    copied << 255 << 1.25 << 16;
    check_str(copied.to_string(), want, "copy constructor");

    fort::char_table assigned;
    assigned << std::oct << std::scientific << std::setprecision(5) << std::setfill('*')
             << std::setw(9);
    assigned = source;
    assigned << 255 << 1.25 << 16;
    check_str(assigned.to_string(), want, "copy assignment");

    fort::char_table move_source(source);
    fort::char_table moved(std::move(move_source));
    moved << 255 << 1.25 << 16;
    check_str(moved.to_string(), want, "move constructor");

    fort::char_table move_assign_source(source);
    fort::char_table move_assigned;
    move_assigned << std::oct << std::scientific << std::setprecision(5) << std::setfill('*')
                  << std::setw(9);
    move_assigned = std::move(move_assign_source);
    move_assigned << 255 << 1.25 << 16;
    check_str(move_assigned.to_string(), want, "move assignment");
}

int main()
{
    basic_table();
    span_and_alignment();
    copy_and_move_formatting();
    return failures != 0;
}
