// C++ consumer: renders Mustache templates with variables, escaping, sections,
// inverted sections, partials, lambdas, objects and a custom escape function.
#include <mstch/mstch.hpp>

#include <cstdio>
#include <memory>
#include <string>

namespace {

int failures = 0;

void check(const char* what, const std::string& got, const std::string& want) {
  if (got != want) {
    std::printf("%s: got '%s', want '%s'\n", what, got.c_str(), want.c_str());
    ++failures;
  }
}

struct person : mstch::object {
  person() { register_methods(this, {{"name", &person::name}}); }
  mstch::node name() { return std::string{"Ann"}; }
};

}  // namespace

int main() {
  check("variable", mstch::render("Hello {{name}}!", mstch::map{{"name", std::string{"World"}}}),
        "Hello World!");
  check("number", mstch::render("{{n}} {{d}} {{t}}",
                                mstch::map{{"n", 42LL}, {"d", 1.5}, {"t", true}}),
        "42 1.5 true");

  mstch::map html{{"x", std::string{"<b>&"}}};
  check("escaped", mstch::render("{{x}}", html), "&lt;b&gt;&amp;");
  check("triple", mstch::render("{{{x}}}", html), "<b>&");
  check("ampersand", mstch::render("{{&x}}", html), "<b>&");

  check("list section",
        mstch::render("{{#items}}{{.}},{{/items}}",
                      mstch::map{{"items", mstch::array{std::string{"a"}, std::string{"b"}}}}),
        "a,b,");
  check("map section",
        mstch::render("{{#p}}{{k}}{{/p}}",
                      mstch::map{{"p", mstch::map{{"k", std::string{"v"}}}}}),
        "v");
  check("false section", mstch::render("[{{#f}}x{{/f}}]", mstch::map{{"f", false}}), "[]");
  check("inverted empty",
        mstch::render("{{^items}}none{{/items}}", mstch::map{{"items", mstch::array{}}}), "none");
  check("inverted nonempty",
        mstch::render("{{^items}}none{{/items}}",
                      mstch::map{{"items", mstch::array{std::string{"a"}}}}),
        "");
  check("comment", mstch::render("a{{! hidden }}b", mstch::map{}), "ab");

  check("partial",
        mstch::render("{{>p}}", mstch::map{{"name", std::string{"World"}}},
                      {{"p", "[{{name}}]"}}),
        "[World]");

  check("lambda no args",
        mstch::render("Hello {{l}}!",
                      mstch::map{{"l", mstch::lambda{[]() -> mstch::node {
                                    return std::string{"World"};
                                  }}}}),
        "Hello World!");
  check("lambda text",
        mstch::render("{{#bold}}{{yay}} :){{/bold}}",
                      mstch::map{{"yay", std::string{"Yay!"}},
                                 {"bold", mstch::lambda{[](const std::string& text) -> mstch::node {
                                    return "<b>" + text + "</b>";
                                  }}}}),
        "<b>Yay! :)</b>");

  check("object",
        mstch::render("{{#p}}{{name}}{{/p}}",
                      mstch::map{{"p", std::shared_ptr<mstch::object>(new person)}}),
        "Ann");

  mstch::config::escape = [](const std::string& s) { return "<" + s + ">"; };
  check("custom escape", mstch::render("{{x}}|{{{x}}}", html), "<<b>&>|<b>&");
  mstch::config::escape = nullptr;

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
