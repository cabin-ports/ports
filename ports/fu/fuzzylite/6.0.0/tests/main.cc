// C++ consumer: import an engine from FLL, run it, and check its outputs.
#include <fl/Headers.h>

#include <cmath>
#include <cstdio>
#include <string>

static int failures = 0;

static void check(bool ok, const char* what, int line) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}
#define CHECK(cond) check((cond), #cond, __LINE__)

static bool approx(fl::scalar actual, fl::scalar expected) {
  return std::fabs(actual - expected) < 1e-8;
}

// Upstream's SimpleDimmer engine (examples/mamdani/SimpleDimmer.fll) and the
// expected outputs of examples/mamdani/SimpleDimmer.fld, whose notice follows.
// Copyright (C) 2010-2017 FuzzyLite Limited.
// SPDX-License-Identifier: GPL-3.0-only
static const char* const kSimpleDimmer =
    "Engine: SimpleDimmer\n"
    "InputVariable: Ambient\n"
    "  enabled: true\n"
    "  range: 0.000 1.000\n"
    "  lock-range: false\n"
    "  term: DARK Triangle 0.000 0.250 0.500\n"
    "  term: MEDIUM Triangle 0.250 0.500 0.750\n"
    "  term: BRIGHT Triangle 0.500 0.750 1.000\n"
    "OutputVariable: Power\n"
    "  enabled: true\n"
    "  range: 0.000 1.000\n"
    "  lock-range: false\n"
    "  aggregation: Maximum\n"
    "  defuzzifier: Centroid 200\n"
    "  default: nan\n"
    "  lock-previous: false\n"
    "  term: LOW Triangle 0.000 0.250 0.500\n"
    "  term: MEDIUM Triangle 0.250 0.500 0.750\n"
    "  term: HIGH Triangle 0.500 0.750 1.000\n"
    "RuleBlock: \n"
    "  enabled: true\n"
    "  conjunction: none\n"
    "  disjunction: none\n"
    "  implication: Minimum\n"
    "  activation: General\n"
    "  rule: if Ambient is DARK then Power is HIGH\n"
    "  rule: if Ambient is MEDIUM then Power is MEDIUM\n"
    "  rule: if Ambient is BRIGHT then Power is LOW\n";

static fl::scalar power(fl::Engine* engine, fl::scalar ambient) {
  engine->setInputValue("Ambient", ambient);
  engine->process();
  return engine->getOutputValue("Power");
}

int main() {
  CHECK(fl::fuzzylite::version() == "6.0");

  fl::Engine* engine = fl::FllImporter().fromString(kSimpleDimmer);
  std::string status;
  CHECK(engine->isReady(&status));
  CHECK(status.empty());
  CHECK(engine->getName() == "SimpleDimmer");
  CHECK(engine->numberOfInputVariables() == 1);
  CHECK(engine->numberOfOutputVariables() == 1);
  CHECK(engine->getRuleBlock(0)->numberOfRules() == 3);

  // Only DARK fires, so Power is the centroid of HIGH.
  CHECK(approx(power(engine, 0.25), 0.75));
  // The .fld row "0.499511241 0.500731707" (sample 511 of 1024).
  CHECK(approx(power(engine, 511.0 / 1023.0), 0.500731707));
  // No rule fires, so Power takes its default.
  CHECK(fl::Op::isNaN(power(engine, 0.0)));
  delete engine;

  bool threw = false;
  try {
    delete fl::FllImporter().fromString("Engine SimpleDimmer\n");
  } catch (const fl::Exception& e) {
    threw = std::string(e.what()).find("expected a colon") != std::string::npos;
  }
  CHECK(threw);

  // FL_BACKTRACE, upstream's default, yields frames; every fallback message
  // ("[backtrace disabled]", "[backtrace error]", ...) starts with '['.
  const std::string backtrace = fl::Exception::btCallStack();
  CHECK(!backtrace.empty() && backtrace[0] != '[');

  if (failures == 0) std::puts("fuzzylite: all checks passed");
  return failures == 0 ? 0 : 1;
}
