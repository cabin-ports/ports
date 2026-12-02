#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ecos.h"
#include "ecos_bb.h"

/* minimize -2x - y  s.t. x + y <= 3.5, x <= 2.5, x >= 0, y >= 0.
   The LP optimum is (2.5, 1) with objective -6; with x and y integer it is
   (2, 1) with objective -5. */
static pfloat Gpr[] = {1, 1, -1, 1, -1};
static idxint Gjc[] = {0, 3, 5};
static idxint Gir[] = {0, 1, 2, 0, 3};
static pfloat c[] = {-2, -1};
static pfloat h[] = {3.5, 2.5, 0, 0};

static int is_close(pfloat a, pfloat b) { return fabs(a - b) < 1e-6; }

int main(void) {
  int failed = 0;

  if (strcmp(ECOS_ver(), "2.0.10") != 0) {
    puts("version mismatch");
    failed = 1;
  }

  pwork *w = ECOS_setup(2, 4, 0, 4, 0, NULL, 0, Gpr, Gjc, Gir, NULL, NULL,
                        NULL, c, h, NULL);
  if (!w) {
    puts("ECOS_setup failed");
    return 1;
  }
  w->stgs->verbose = 0;
  idxint flag = ECOS_solve(w);
  pfloat obj = c[0] * w->x[0] + c[1] * w->x[1];
  if (flag != ECOS_OPTIMAL || !is_close(w->x[0], 2.5) || !is_close(w->x[1], 1.0) ||
      !is_close(obj, -6.0)) {
    printf("LP: flag %ld x = (%f, %f) obj %f\n", (long)flag, w->x[0], w->x[1],
           obj);
    failed = 1;
  }
  ECOS_cleanup(w, 0);

  idxint int_idx[] = {0, 1};
  ecos_bb_pwork *bb = ECOS_BB_setup(2, 4, 0, 4, 0, NULL, 0, Gpr, Gjc, Gir,
                                    NULL, NULL, NULL, c, h, NULL, 0, NULL, 2,
                                    int_idx, NULL);
  if (!bb) {
    puts("ECOS_BB_setup failed");
    return 1;
  }
  bb->stgs->verbose = 0;
  bb->ecos_prob->stgs->verbose = 0;
  flag = ECOS_BB_solve(bb);
  obj = c[0] * bb->x[0] + c[1] * bb->x[1];
  if (flag != MI_OPTIMAL_SOLN || !is_close(bb->x[0], 2.0) || !is_close(bb->x[1], 1.0) ||
      !is_close(obj, -5.0)) {
    printf("MILP: flag %ld x = (%f, %f) obj %f\n", (long)flag, bb->x[0],
           bb->x[1], obj);
    failed = 1;
  }
  ECOS_BB_cleanup(bb, 0);

  return failed;
}
