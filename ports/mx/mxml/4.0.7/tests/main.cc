#include <mxml.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(c)                                                  \
  do {                                                            \
    if (!(c)) {                                                   \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      ++failures;                                                 \
    }                                                             \
  } while (0)

int main(void) {
  mxml_options_t *opts = mxmlOptionsNew();
  mxml_node_t *tree, *a, *b;
  char *s;

  CHECK(opts != NULL);
  mxmlOptionsSetTypeValue(opts, MXML_TYPE_OPAQUE);
  tree = mxmlLoadString(NULL, opts,
                        "<?xml version=\"1.0\"?><a x=\"1\"><b>hi</b><b>there</b></a>");
  CHECK(tree != NULL);

  a = mxmlFindElement(tree, tree, "a", NULL, NULL, MXML_DESCEND_ALL);
  CHECK(a != NULL);
  CHECK(a && strcmp(mxmlElementGetAttr(a, "x"), "1") == 0);
  CHECK(a && mxmlElementGetAttr(a, "y") == NULL);

  b = mxmlFindElement(a, a, "b", NULL, NULL, MXML_DESCEND_ALL);
  CHECK(b != NULL);
  CHECK(b && strcmp(mxmlGetOpaque(mxmlGetFirstChild(b)), "hi") == 0);
  b = mxmlFindElement(b, a, "b", NULL, NULL, MXML_DESCEND_ALL);
  CHECK(b != NULL);
  CHECK(b && strcmp(mxmlGetOpaque(mxmlGetFirstChild(b)), "there") == 0);
  CHECK(mxmlFindElement(b, a, "b", NULL, NULL, MXML_DESCEND_ALL) == NULL);
  mxmlDelete(tree);

  tree = mxmlNewXML("1.0");
  a = mxmlNewElement(tree, "c");
  mxmlNewText(a, false, "t");
  mxmlElementSetAttr(a, "k", "v");
  s = mxmlSaveAllocString(tree, NULL);
  CHECK(s != NULL);
  CHECK(s && strstr(s, "<c k=\"v\">t</c>") != NULL);
  free(s);
  mxmlDelete(tree);

  CHECK(mxmlLoadString(NULL, NULL, "<a><b></a>") == NULL);

  mxmlOptionsDelete(opts);
  return failures != 0;
}
