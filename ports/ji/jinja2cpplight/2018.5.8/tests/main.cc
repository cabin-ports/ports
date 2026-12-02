#include <Jinja2CppLight/Jinja2CppLight.h>

#include <cstdio>
#include <string>

static int failures = 0;

static void check(const std::string &got, const std::string &want, int line) {
  if (got != want) {
    std::fprintf(stderr, "main.cc:%d: got [%s], want [%s]\n", line, got.c_str(),
                 want.c_str());
    ++failures;
  }
}
#define CHECK_EQ(got, want) check((got), (want), __LINE__)

static std::string render(const std::string &source) {
  Jinja2CppLight::Template t(source);
  return t.render();
}

int main() {
  {
    Jinja2CppLight::Template t("{{a}}|{{b}}|{{c}}|{{d}}");
    t.setValue("a", 3);
    t.setValue("b", 12.123f);
    t.setValue("c", "rain");
    t.setValue("d", Jinja2CppLight::TupleValue::create(10, 20.256, "Hello World!"));
    CHECK_EQ(t.render(), "3|12.123|rain|{10, 20.256, Hello World!}");
  }
  {
    Jinja2CppLight::Template t("{% for i in range(its) %}[{{i}}]{% endfor %}");
    t.setValue("its", 3);
    CHECK_EQ(t.render(), "[0][1][2]");
  }
  CHECK_EQ(render("abc{% if False %}def{% endif %}ghi"), "abcghi");
  CHECK_EQ(render("abc{% if True %}def{% endif %}ghi"), "abcdefghi");
  CHECK_EQ(render("abc{% if not False %}def{% endif %}ghi"), "abcdefghi");
  {
    std::string what = "no exception";
    try {
      render("This is my {{avalue}} template.");
    } catch (const Jinja2CppLight::render_error &e) {
      what = e.what();
    }
    CHECK_EQ(what, "name avalue not defined");
  }
  return failures != 0;
}
