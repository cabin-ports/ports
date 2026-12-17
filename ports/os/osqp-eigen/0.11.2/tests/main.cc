#include <OsqpEigen/Debug.hpp>
#include <OsqpEigen/OsqpEigen.h>
#include <iostream>

int main() {
    if (&OsqpEigen::debugStream() != &std::cerr)
        return 1;

    // Minimize (x^2 + y^2)/2 - 2x subject to x + y = 1.
    Eigen::SparseMatrix<double> hessian(2, 2), constraint(1, 2);
    hessian.setIdentity();
    constraint.insert(0, 0) = 1;
    constraint.insert(0, 1) = 1;
    Eigen::Vector2d gradient(-2, 0);
    Eigen::VectorXd bound(1);
    bound << 1;

    OsqpEigen::Solver solver;
    solver.settings()->setVerbosity(false);
    solver.settings()->setPolish(true);
    solver.data()->setNumberOfVariables(2);
    solver.data()->setNumberOfConstraints(1);
    if (!solver.data()->setHessianMatrix(hessian) ||
        !solver.data()->setGradient(gradient) ||
        !solver.data()->setLinearConstraintsMatrix(constraint) ||
        !solver.data()->setBounds(bound, bound) || !solver.initSolver())
        return 2;
    if (solver.solveProblem() != OsqpEigen::ErrorExitFlag::NoError ||
        solver.getStatus() != OsqpEigen::Status::Solved)
        return 3;

    Eigen::Vector2d solution;
    if (!solver.getPrimalVariable(solution))
        return 4;
    return solution.isApprox(Eigen::Vector2d(1.5, -0.5), 1e-6) ? 0 : 5;
}
