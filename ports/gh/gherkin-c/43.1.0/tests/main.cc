/* The same checks through the headers' extern "C" guards. */
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include "ast_builder.h"
#include "compiler.h"
#include "error.h"
#include "gherkin_document.h"
#include "id_generator.h"
#include "incrementing_id_generator.h"
#include "parser.h"
#include "pickle.h"
#include "scenario.h"
#include "string_token_scanner.h"
#include "token_matcher.h"

static int failures = 0;

#define CHECK(cond) \
  do { \
    if (!(cond)) { \
      fprintf(stderr, "main.cc:%d: check failed: %s\n", __LINE__, #cond); \
      ++failures; \
    } \
  } while (0)

/* testdata/good/minimal.feature, parsed and compiled as c/README.md shows. */
static void good(void) {
  TokenMatcher* matcher = TokenMatcher_new(L"en");
  IdGenerator* ids = IncrementingIdGenerator_new();
  Builder* builder = AstBuilder_new(ids);
  Parser* parser = Parser_new(builder);
  Compiler* compiler = Compiler_new(ids);
  const wchar_t* source =
      L"Feature: Minimal\n\n  Scenario: minimalistic\n    Given the minimalism\n";
  TokenScanner* scanner = StringTokenScanner_new(source);

  CHECK(Parser_parse(parser, matcher, scanner) == 0);
  if (!Parser_has_more_errors(parser)) {
    const GherkinDocument* doc = AstBuilder_get_result(builder, "minimal.feature");
    const Feature* feature = doc->feature;
    CHECK(wcscmp(doc->uri, L"minimal.feature") == 0);
    CHECK(wcscmp(feature->keyword, L"Feature") == 0);
    CHECK(wcscmp(feature->name, L"Minimal") == 0);
    CHECK(wcscmp(feature->language, L"en") == 0);
    CHECK(feature->location.line == 1 && feature->location.column == 1);
    CHECK(feature->child_definitions->child_definition_count == 1);
    if (feature->child_definitions->child_definition_count == 1) {
      const Scenario* scenario =
          reinterpret_cast<const Scenario*>(feature->child_definitions->child_definitions[0]);
      CHECK(scenario->type == Gherkin_Scenario);
      CHECK(wcscmp(scenario->name, L"minimalistic") == 0);
      CHECK(scenario->location.line == 3 && scenario->location.column == 3);
      CHECK(scenario->steps->step_count == 1);
      if (scenario->steps->step_count == 1) {
        const Step* step = &scenario->steps->steps[0];
        CHECK(wcscmp(step->keyword, L"Given ") == 0);
        CHECK(wcscmp(step->text, L"the minimalism") == 0);
        CHECK(step->keyword_type == Keyword_Context);
        CHECK(step->location.line == 4 && step->location.column == 5);
      }
    }

    CHECK(Compiler_compile(compiler, doc, source) == 0);
    CHECK(Compiler_has_more_pickles(compiler));
    if (Compiler_has_more_pickles(compiler)) {
      const Pickle* pickle = Compiler_next_pickle(compiler);
      CHECK(wcscmp(pickle->name, L"minimalistic") == 0);
      CHECK(wcscmp(pickle->language, L"en") == 0);
      CHECK(pickle->steps->step_count == 1);
      if (pickle->steps->step_count == 1) {
        CHECK(wcscmp(pickle->steps->steps[0].text, L"the minimalism") == 0);
        CHECK(pickle->steps->steps[0].pickle_step_type == Pickle_Step_Context);
      }
      Pickle_delete(pickle);
    }
    CHECK(!Compiler_has_more_pickles(compiler));
    GherkinDocument_delete(doc);
  }

  TokenScanner_delete(scanner);
  Compiler_delete(compiler);
  Parser_delete(parser);
  AstBuilder_delete(builder);
  ids->id_generator_delete(ids);
  TokenMatcher_delete(matcher);
}

/* testdata/bad/not_gherkin.feature and the error its .errors.ndjson expects. */
static void bad(void) {
  TokenMatcher* matcher = TokenMatcher_new(L"en");
  IdGenerator* ids = IncrementingIdGenerator_new();
  Builder* builder = AstBuilder_new(ids);
  Parser* parser = Parser_new(builder);
  TokenScanner* scanner = StringTokenScanner_new(L"not gherkin\n");

  CHECK(Parser_parse(parser, matcher, scanner) != 0);
  CHECK(Parser_has_more_errors(parser));
  if (Parser_has_more_errors(parser)) {
    Error* error = Parser_next_error(parser);
    CHECK(error->location.line == 1 && error->location.column == 1);
    CHECK(wcscmp(error->error_text,
                 L"(1:1): expected: #EOF, #Language, #TagLine, #FeatureLine, "
                 L"#Comment, #Empty, got 'not gherkin'") == 0);
    Error_delete(error);
  }
  CHECK(!Parser_has_more_errors(parser));

  TokenScanner_delete(scanner);
  Parser_delete(parser);
  AstBuilder_delete(builder);
  ids->id_generator_delete(ids);
  TokenMatcher_delete(matcher);
}

int main(void) {
  good();
  bad();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
