// The C++ consumer: the two-variable QP of upstream's examples/osqp_simple_demo.c,
// solved to its analytic optimum, solved again after an update of q, and set up
// once more with bounds that fail validation; plus the configured version,
// types and capabilities.
#include <osqp.h>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

bool ok = true;

void check(bool pass, const char *what) {
    if (!pass) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ok = false;
    }
}

bool near(OSQPFloat a, double b) { return std::fabs(a - b) < 1e-6; }

} // namespace

int main() {
    // minimize 1/2 x'Px + q'x subject to l <= Ax <= u, with P = [[4,1],[1,2]]
    // (upper triangle) and A = [[1,1],[1,0],[0,1]].
    OSQPFloat P_x[3] = {4.0, 1.0, 2.0};
    OSQPInt P_i[3] = {0, 0, 1};
    OSQPInt P_p[3] = {0, 1, 3};
    OSQPFloat q[2] = {1.0, 1.0};
    OSQPFloat A_x[4] = {1.0, 1.0, 1.0, 1.0};
    OSQPInt A_i[4] = {0, 1, 0, 2};
    OSQPInt A_p[3] = {0, 2, 4};
    OSQPFloat l[3] = {1.0, 0.0, 0.0};
    OSQPFloat u[3] = {1.0, 0.7, 0.7};
    const OSQPFloat q_new[2] = {1.0, 2.0};
    const OSQPFloat l_bad[3] = {1.0, 0.8, 0.0}; // l[1] > u[1]

    check(std::strcmp(osqp_version(), "1.0.0") == 0, "version");
    check(sizeof(OSQPInt) == 8 && sizeof(OSQPFloat) == sizeof(double), "types");
    check(osqp_capabilities() == (OSQP_CAPABILITY_DIRECT_SOLVER | OSQP_CAPABILITY_CODEGEN |
                                  OSQP_CAPABILITY_UPDATE_MATRICES | OSQP_CAPABILITY_DERIVATIVES),
          "capabilities");

    OSQPSettings *settings = OSQPSettings_new();
    OSQPCscMatrix *P = OSQPCscMatrix_new(2, 2, 3, P_x, P_i, P_p);
    OSQPCscMatrix *A = OSQPCscMatrix_new(3, 2, 4, A_x, A_i, A_p);
    if (!settings || !P || !A) {
        std::fprintf(stderr, "FAIL: allocation\n");
        return 1;
    }
    settings->verbose = 0;
    settings->polishing = 1;

    OSQPSolver *solver = nullptr;
    check(osqp_setup(&solver, P, q, A, l, u, 3, 2, settings) == OSQP_NO_ERROR, "setup");
    if (!solver) {
        std::fprintf(stderr, "FAIL: no solver\n");
        return 1;
    }
    check(osqp_solve(solver) == OSQP_NO_ERROR, "solve");
    check(solver->info->status_val == OSQP_SOLVED, "status");
    check(solver->info->status_polish == OSQP_POLISH_SUCCESS, "polish");
    // x0 + x1 = 1 with x1 at its upper bound: x = (0.3, 0.7), whose bound
    // multipliers are y = (-2.9, 0, 0.2).
    const OSQPFloat *x = solver->solution->x;
    const OSQPFloat *y = solver->solution->y;
    check(near(x[0], 0.3) && near(x[1], 0.7), "x");
    check(near(y[0], -2.9) && near(y[1], 0.0) && near(y[2], 0.2), "y");
    check(near(solver->info->obj_val, 1.88), "objective");

    // q = (1, 2) moves the optimum inside the box: x = (0.5, 0.5).
    check(osqp_update_data_vec(solver, q_new, nullptr, nullptr) == OSQP_NO_ERROR, "update q");
    check(osqp_solve(solver) == OSQP_NO_ERROR, "second solve");
    check(solver->info->status_val == OSQP_SOLVED, "second status");
    check(solver->info->status_polish == OSQP_POLISH_SUCCESS, "second polish");
    x = solver->solution->x;
    y = solver->solution->y;
    check(near(x[0], 0.5) && near(x[1], 0.5), "second x");
    check(near(y[0], -3.5) && near(y[1], 0.0) && near(y[2], 0.0), "second y");
    check(near(solver->info->obj_val, 2.5), "second objective");

    OSQPSolver *rejected = nullptr;
    check(osqp_setup(&rejected, P, q, A, l_bad, u, 3, 2, settings) == OSQP_DATA_VALIDATION_ERROR,
          "inverted bounds rejected");
    check(rejected == nullptr, "no solver for rejected data");
    check(std::strcmp(osqp_error_message(OSQP_DATA_VALIDATION_ERROR), "Problem data validation.") == 0,
          "error message");

    check(osqp_cleanup(solver) == OSQP_NO_ERROR, "cleanup");
    OSQPCscMatrix_free(A);
    OSQPCscMatrix_free(P);
    OSQPSettings_free(settings);
    return ok ? 0 : 1;
}
