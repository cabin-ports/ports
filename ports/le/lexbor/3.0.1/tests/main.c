/* lexbor from C: the version macro; an HTML parse with a lookup by tag
 * name, the body's text content and the document serialized back; a CSS
 * class selector picking one of two elements; a Shift_JIS decode; and a URL
 * parse with an IDNA host, a port and dot-segment removal. */
#include <lexbor/core/core.h>
#include <lexbor/css/css.h>
#include <lexbor/encoding/encoding.h>
#include <lexbor/html/html.h>
#include <lexbor/selectors/selectors.h>
#include <lexbor/url/url.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, int line, const char *what)
{
    if (!ok) {
        fprintf(stderr, "main.c:%d: check failed: %s\n", line, what);
        ++failures;
    }
}

#define CHECK(expr) check((expr) != 0, __LINE__, #expr)

static int str_is(const lxb_char_t *data, size_t len, const char *expected)
{
    return data != NULL && len == strlen(expected)
           && memcmp(data, expected, len) == 0;
}

typedef struct {
    char data[128];
    size_t len;
} buffer_t;

static lxb_status_t append(const lxb_char_t *data, size_t len, void *ctx)
{
    buffer_t *buf = (buffer_t *) ctx;
    if (buf->len + len > sizeof(buf->data)) {
        return LXB_STATUS_ERROR;
    }
    memcpy(buf->data + buf->len, data, len);
    buf->len += len;
    return LXB_STATUS_OK;
}

static int buf_is(const buffer_t *buf, const char *expected)
{
    return str_is((const lxb_char_t *) buf->data, buf->len, expected);
}

static lxb_status_t on_match(lxb_dom_node_t *node,
                             lxb_css_selector_specificity_t spec, void *ctx)
{
    lxb_dom_node_t **found = (lxb_dom_node_t **) ctx;
    (void) spec;
    found[found[0] == NULL ? 0 : 1] = node;
    return LXB_STATUS_OK;
}

static void test_html(void)
{
    static const char html[] = "<div id=a><p>Hi</p><p>there</p></div>";
    lxb_html_document_t *doc = lxb_html_document_create();
    lxb_dom_collection_t *ps;
    lxb_dom_node_t *body;
    lexbor_str_t out = {0};
    lxb_char_t *text;
    size_t len = 0;

    CHECK(doc != NULL);
    CHECK(lxb_html_document_parse(doc, (const lxb_char_t *) html,
                                  sizeof(html) - 1) == LXB_STATUS_OK);
    body = lxb_dom_interface_node(lxb_html_document_body_element(doc));
    CHECK(body != NULL);

    ps = lxb_dom_collection_make(&doc->dom_document, 4);
    CHECK(lxb_dom_elements_by_tag_name(lxb_dom_interface_element(body), ps,
                                       (const lxb_char_t *) "p", 1)
          == LXB_STATUS_OK);
    CHECK(lxb_dom_collection_length(ps) == 2);
    text = lxb_dom_node_text_content(
        lxb_dom_interface_node(lxb_dom_collection_element(ps, 1)), &len);
    CHECK(str_is(text, len, "there"));
    lxb_dom_document_destroy_text(&doc->dom_document, text);
    lxb_dom_collection_destroy(ps, true);

    text = lxb_dom_node_text_content(body, &len);
    CHECK(len == 7);
    CHECK(str_is(text, len, "Hithere"));
    lxb_dom_document_destroy_text(&doc->dom_document, text);

    CHECK(lxb_html_serialize_tree_str(lxb_dom_interface_node(doc), &out)
          == LXB_STATUS_OK);
    CHECK(str_is(out.data, out.length,
                 "<html><head></head><body><div id=\"a\"><p>Hi</p>"
                 "<p>there</p></div></body></html>"));
    lexbor_str_destroy(&out, doc->dom_document.text, false);

    lxb_html_document_destroy(doc);
}

static void test_selectors(void)
{
    static const char html[] = "<p class=x>one</p><p class=y>two</p>";
    static const char selector[] = ".y";
    lxb_html_document_t *doc = lxb_html_document_create();
    lxb_css_parser_t *parser = lxb_css_parser_create();
    lxb_selectors_t *selectors = lxb_selectors_create();
    lxb_css_selector_list_t *list;
    lxb_dom_node_t *found[2] = {NULL, NULL};
    lxb_char_t *text;
    size_t len = 0;

    CHECK(lxb_html_document_parse(doc, (const lxb_char_t *) html,
                                  sizeof(html) - 1) == LXB_STATUS_OK);
    CHECK(lxb_css_parser_init(parser, NULL) == LXB_STATUS_OK);
    CHECK(lxb_selectors_init(selectors) == LXB_STATUS_OK);

    list = lxb_css_selectors_parse(parser, (const lxb_char_t *) selector,
                                   sizeof(selector) - 1);
    CHECK(list != NULL);
    CHECK(lxb_selectors_find(selectors, lxb_dom_interface_node(doc), list,
                             on_match, found) == LXB_STATUS_OK);
    CHECK(found[0] != NULL);
    CHECK(found[1] == NULL);
    if (found[0] != NULL) {
        text = lxb_dom_node_text_content(found[0], &len);
        CHECK(str_is(text, len, "two"));
        lxb_dom_document_destroy_text(&doc->dom_document, text);
    }

    lxb_selectors_destroy(selectors, true);
    lxb_css_parser_destroy(parser, true);
    lxb_css_selector_list_destroy_memory(list);
    lxb_html_document_destroy(doc);
}

static void test_encoding(void)
{
    /* Shift_JIS: 日 (93 FA), 本 (96 7B), half-width katakana A (B1), 'A'. */
    static const char sjis[] = "\x93\xFA\x96\x7B\xB1" "A";
    const lxb_char_t *data = (const lxb_char_t *) sjis;
    const lxb_char_t *end = data + sizeof(sjis) - 1;
    const lxb_encoding_data_t *enc = lxb_encoding_data(LXB_ENCODING_SHIFT_JIS);
    lxb_codepoint_t cp[8];
    lxb_encoding_decode_t decode;

    CHECK(enc != NULL);
    CHECK(lxb_encoding_decode_init(&decode, enc, cp, 8) == LXB_STATUS_OK);
    CHECK(enc->decode(&decode, &data, end) == LXB_STATUS_OK);
    CHECK(lxb_encoding_decode_finish(&decode) == LXB_STATUS_OK);
    CHECK(lxb_encoding_decode_buf_used(&decode) == 4);
    CHECK(cp[0] == 0x65E5);
    CHECK(cp[1] == 0x672C);
    CHECK(cp[2] == 0xFF71);
    CHECK(cp[3] == 0x0041);
}

static void test_url(void)
{
    /* "B\xC3\xBC" is "Bü" in UTF-8. */
    static const char input[] = "https://B\xC3\xBC" "cher.EXAMPLE:8080/a/./b/../c?q=1";
    lxb_url_parser_t parser;
    lxb_url_t *url;
    buffer_t scheme = {{0}, 0}, host = {{0}, 0}, path = {{0}, 0};

    CHECK(lxb_url_parser_init(&parser, NULL) == LXB_STATUS_OK);
    url = lxb_url_parse(&parser, NULL, (const lxb_char_t *) input,
                        sizeof(input) - 1);
    lxb_url_parser_destroy(&parser, false);
    CHECK(url != NULL);
    if (url == NULL) {
        return;
    }

    CHECK(lxb_url_serialize_scheme(url, append, &scheme) == LXB_STATUS_OK);
    CHECK(buf_is(&scheme, "https"));
    CHECK(lxb_url_host(url)->type == LXB_URL_HOST_TYPE_DOMAIN);
    CHECK(lxb_url_serialize_host(lxb_url_host(url), append, &host)
          == LXB_STATUS_OK);
    CHECK(buf_is(&host, "xn--bcher-kva.example"));
    CHECK(lxb_url_has_port(url));
    CHECK(lxb_url_port(url) == 8080);
    CHECK(lxb_url_serialize_path(lxb_url_path(url), append, &path)
          == LXB_STATUS_OK);
    CHECK(buf_is(&path, "/a/c"));

    lxb_url_memory_destroy(url);
}

int main(void)
{
    CHECK(strcmp(LEXBOR_VERSION_STRING, "3.0.1") == 0);
    test_html();
    test_selectors();
    test_encoding();
    test_url();
    if (failures != 0) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    puts("lexbor C consumer: ok");
    return 0;
}
