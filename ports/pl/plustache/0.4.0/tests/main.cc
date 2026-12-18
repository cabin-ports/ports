#include <plustache/context.hpp>
#include <plustache/plustache_types.hpp>
#include <plustache/template.hpp>
#include <plustache/version.h>

int main() {
  Plustache::template_t renderer;
  PlustacheTypes::ObjectType item{{"name", "<A&B>"}};
  if (renderer.render("{{ name }}|{{{name}}}", item) != "&lt;A&amp;B&gt;|<A&B>")
    return 1;

  Plustache::Context context;
  context.add("version", PLUSTACHE_VERSION);
  context.add("items", item);
  context.add("items", PlustacheTypes::ObjectType{{"name", "C"}});
  if (renderer.render("{{#items}}[{{version}} {{name}}]{{/items}}", context) !=
      "[0.4.0 &lt;A&amp;B&gt;][0.4.0 C]")
    return 2;
  return 0;
}
