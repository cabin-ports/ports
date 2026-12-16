#include <mstch/mstch.hpp>

#include <iostream>
#include <string>

namespace {

int failures = 0;

void check(const std::string& got, const std::string& want, const char* what) {
  if (got != want) {
    std::cerr << what << ": got [" << got << "], want [" << want << "]\n";
    ++failures;
  }
}

class person : public mstch::object {
 public:
  explicit person(std::string name) : name_(std::move(name)) {
    register_methods(this, {{"name", &person::name}});
  }
  mstch::node name() { return name_; }

 private:
  std::string name_;
};

}  // namespace

int main() {
  check(mstch::render("Hello {{who}}!", mstch::map{{"who", std::string{"World"}}}),
        "Hello World!", "variable");

  check(mstch::render("{{a}} {{{a}}} {{&a}}", mstch::map{{"a", std::string{"<&>"}}}),
        "&lt;&amp;&gt; <&> <&>", "escaping");

  mstch::map names{{"names", mstch::array{mstch::map{{"name", std::string{"Chris"}}},
                                          mstch::map{{"name", std::string{"Mark"}}}}}};
  check(mstch::render("{{#names}}Hi {{name}}!\n{{/names}}", names),
        "Hi Chris!\nHi Mark!\n", "section");
  check(mstch::render("{{#names}}{{> user}}{{/names}}", names,
                      {{"user", "<{{name}}>"}}),
        "<Chris><Mark>", "partial");

  mstch::map empty{{"items", mstch::array{}}, {"n", 42}, {"d", 1.5}, {"b", true}};
  check(mstch::render("{{^items}}none{{/items}}", empty), "none", "inverted section");
  check(mstch::render("{{n}} {{d}} {{#b}}yes{{/b}}", empty), "42 1.5 yes", "scalars");

  check(mstch::render("Hello {{lambda}}!",
                      mstch::map{{"lambda", mstch::lambda{[]() -> mstch::node {
                                    return std::string{"World"};
                                  }}}}),
        "Hello World!", "lambda");
  check(mstch::render("{{#bold}}{{y}}{{/bold}}",
                      mstch::map{{"y", std::string{"Yay"}},
                                 {"bold", mstch::lambda{[](const std::string& t) -> mstch::node {
                                    return "<b>" + t + "</b>";
                                  }}}}),
        "<b>Yay</b>", "lambda with text");

  check(mstch::render("{{#p}}{{name}}{{/p}}",
                      mstch::map{{"p", std::make_shared<person>("Ada")}}),
        "Ada", "object");

  check(mstch::render("{{=<% %>=}}<% x %>", mstch::map{{"x", std::string{"d"}}}),
        "d", "delimiters");

  mstch::config::escape = [](const std::string& s) { return "[" + s + "]"; };
  check(mstch::render("{{x}}", mstch::map{{"x", std::string{"v"}}}), "[v]",
        "config::escape");

  return failures == 0 ? 0 : 1;
}
