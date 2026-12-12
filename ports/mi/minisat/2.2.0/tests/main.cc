#include <core/Dimacs.h>
#include <core/Solver.h>
#include <simp/SimpSolver.h>

#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
              #cond);                                                  \
      exit(1);                                                         \
    }                                                                  \
  } while (0)

using namespace Minisat;

// Satisfiable formula (a|b|c)(!a|c)(!b|c)(!a|!c); b is free.
// Every model sets a false and c true.
static const int kSat[][3] = {{1, 2, 3}, {-1, 3, 0}, {-2, 3, 0}, {-1, -3, 0}};

static Lit lit(int dimacs) {
  return dimacs > 0 ? mkLit(dimacs - 1) : ~mkLit(-dimacs - 1);
}

// SimpSolver may eliminate a variable on the first solve; assumptions and later
// clauses may only mention frozen ones.
static void freeze(Solver&, Var) {}
static void freeze(SimpSolver& s, Var v) { s.setFrozen(v, true); }

template <class S>
static void test_sat() {
  S s;
  for (int i = 0; i < 3; i++) freeze(s, s.newVar());
  for (int i = 0; i < 4; i++) {
    vec<Lit> c;
    for (int j = 0; j < 3 && kSat[i][j] != 0; j++) c.push(lit(kSat[i][j]));
    CHECK(s.addClause(c));
  }
  CHECK(s.nVars() == 3);
  CHECK(s.nClauses() == 4);
  CHECK(s.solve());
  CHECK(s.modelValue(0) == l_False);
  CHECK(s.modelValue(2) == l_True);
  for (int i = 0; i < 4; i++) {
    bool satisfied = false;
    for (int j = 0; j < 3 && kSat[i][j] != 0; j++)
      satisfied = satisfied || s.modelValue(lit(kSat[i][j])) == l_True;
    CHECK(satisfied);
  }

  // Assumptions: c = false contradicts (!a|c)(!b|c)(a|b|c).
  vec<Lit> assumps;
  assumps.push(~mkLit(2));
  CHECK(!s.solve(assumps));
  CHECK(s.conflict.size() > 0);
  CHECK(s.solve());  // The assumption was not added permanently.

  // Adding the unit clause (!c) makes the formula unsatisfiable.
  s.addClause(~mkLit(2));
  CHECK(!s.solve());
}

// Three pigeons into two holes: variable 2*p+h puts pigeon p in hole h.
template <class S>
static void test_pigeonhole() {
  S s;
  for (int i = 0; i < 6; i++) s.newVar();
  for (int p = 0; p < 3; p++) s.addClause(mkLit(2 * p), mkLit(2 * p + 1));
  for (int h = 0; h < 2; h++)
    for (int p = 0; p < 3; p++)
      for (int q = p + 1; q < 3; q++) s.addClause(~mkLit(2 * p + h), ~mkLit(2 * q + h));
  CHECK(!s.solve());
  CHECK(!s.okay());
}

// Two pigeons into two holes is satisfiable, and the model is a matching.
template <class S>
static void test_matching() {
  S s;
  for (int i = 0; i < 4; i++) s.newVar();
  for (int p = 0; p < 2; p++) s.addClause(mkLit(2 * p), mkLit(2 * p + 1));
  for (int h = 0; h < 2; h++) s.addClause(~mkLit(h), ~mkLit(2 + h));
  CHECK(s.solve());
  for (int h = 0; h < 2; h++)
    CHECK(!(s.modelValue(mkLit(h)) == l_True && s.modelValue(mkLit(2 + h)) == l_True));
  for (int p = 0; p < 2; p++)
    CHECK(s.modelValue(mkLit(2 * p)) == l_True || s.modelValue(mkLit(2 * p + 1)) == l_True);
}

// parse_DIMACS reads through zlib's gz API, which reads plain text too.
static void test_dimacs() {
  const char* path = "minisat_consumer_test.cnf";
  FILE* f = fopen(path, "wb");
  CHECK(f != NULL);
  fputs("c example\np cnf 2 2\n1 2 0\n-1 0\n", f);
  fclose(f);

  gzFile in = gzopen(path, "rb");
  CHECK(in != NULL);
  Solver s;
  parse_DIMACS(in, s);
  gzclose(in);
  remove(path);

  CHECK(s.nVars() == 2);
  CHECK(s.nClauses() == 1);  // (-1) is a unit and is not stored as a clause.
  CHECK(s.solve());
  CHECK(s.modelValue(0) == l_False);
  CHECK(s.modelValue(1) == l_True);
}

#ifdef _WIN32
// parse_DIMACS's StreamBuffer is a 1 MiB stack array, Windows' default stack.
static DWORD WINAPI dimacs_thread(LPVOID) {
  test_dimacs();
  return 0;
}

static void run_dimacs() {
  HANDLE t = CreateThread(NULL, 8 << 20, dimacs_thread, NULL,
                          STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
  CHECK(t != NULL);
  WaitForSingleObject(t, INFINITE);
  CloseHandle(t);
}
#else
static void run_dimacs() { test_dimacs(); }
#endif

int main() {
  test_sat<Solver>();
  test_sat<SimpSolver>();
  test_pigeonhole<Solver>();
  test_pigeonhole<SimpSolver>();
  test_matching<Solver>();
  test_matching<SimpSolver>();
  run_dimacs();

  Solver s;
  CHECK(l_True == lbool(true));
  CHECK(l_False == lbool(false));
  CHECK(var(~mkLit(5)) == 5 && sign(~mkLit(5)));
  CHECK(s.nVars() == 0);
  return 0;
}
