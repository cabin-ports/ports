#include <minisat/core/Solver.h>

#include <cstdio>
#include <vector>

using namespace Minisat;

static int failures = 0;

#define CHECK(c)                                          \
  do {                                                    \
    if (!(c)) {                                           \
      std::printf("FAIL line %d: %s\n", __LINE__, #c);    \
      ++failures;                                         \
    }                                                     \
  } while (0)

int main() {
  // (a|b) & (~a|c) & (~b|c) & (~a|~c): the only model is a=F b=T c=T.
  {
    Solver s;
    Var a = s.newVar(), b = s.newVar(), c = s.newVar();
    s.addClause(mkLit(a), mkLit(b));
    s.addClause(~mkLit(a), mkLit(c));
    s.addClause(~mkLit(b), mkLit(c));
    s.addClause(~mkLit(a), ~mkLit(c));
    CHECK(s.nVars() == 3);
    CHECK(s.solve());
    CHECK(s.modelValue(a) == l_False);
    CHECK(s.modelValue(b) == l_True);
    CHECK(s.modelValue(c) == l_True);
    // Assuming a contradicts the clauses; the solver stays usable.
    CHECK(!s.solve(mkLit(a)));
    CHECK(s.solve(~mkLit(a)));
  }

  // Pigeonhole: 5 pigeons in 4 holes is unsatisfiable.
  {
    const int P = 5, H = 4;
    Solver s;
    std::vector<std::vector<Var>> v(P, std::vector<Var>(H));
    for (auto& row : v)
      for (auto& x : row) x = s.newVar();
    for (int p = 0; p < P; ++p) {
      vec<Lit> some;
      for (int h = 0; h < H; ++h) some.push(mkLit(v[p][h]));
      s.addClause(some);
    }
    for (int h = 0; h < H; ++h)
      for (int p = 0; p < P; ++p)
        for (int q = p + 1; q < P; ++q) s.addClause(~mkLit(v[p][h]), ~mkLit(v[q][h]));
    CHECK(!s.solve());
  }

  // 4 pigeons in 4 holes is satisfiable and the model is a valid assignment.
  {
    const int P = 4, H = 4;
    Solver s;
    std::vector<std::vector<Var>> v(P, std::vector<Var>(H));
    for (auto& row : v)
      for (auto& x : row) x = s.newVar();
    for (int p = 0; p < P; ++p) {
      vec<Lit> some;
      for (int h = 0; h < H; ++h) some.push(mkLit(v[p][h]));
      s.addClause(some);
    }
    for (int h = 0; h < H; ++h)
      for (int p = 0; p < P; ++p)
        for (int q = p + 1; q < P; ++q) s.addClause(~mkLit(v[p][h]), ~mkLit(v[q][h]));
    CHECK(s.solve());
    for (int p = 0; p < P; ++p) {
      int holes = 0;
      for (int h = 0; h < H; ++h) holes += s.modelValue(v[p][h]) == l_True;
      CHECK(holes >= 1);
    }
    for (int h = 0; h < H; ++h) {
      int n = 0;
      for (int p = 0; p < P; ++p) n += s.modelValue(v[p][h]) == l_True;
      CHECK(n <= 1);
    }
  }
  return failures ? 1 : 0;
}
