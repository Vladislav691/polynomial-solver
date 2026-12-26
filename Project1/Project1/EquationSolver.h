#pragma once

#include <cmath>

#include "Polynomial.h"

namespace PolynomialSolver
{
    using namespace std;

    constexpr double VerificationTolerance = 1e-8;

    enum class SolutionKind
    {
        Finite,
        None,
        Infinite
    };

    enum class RootSearchKind
    {
        Boundary,
        CriticalPoint,
        SignChange
    };

    struct RootSearchStep
    {
        RootSearchKind kind;
        double left;
        double right;
        bool leftPositive = false;
    };

    struct Solution
    {
        SolutionKind kind = SolutionKind::Finite;
        vector<Complex> roots;
        bool verified = false;
        vector<RootSearchStep> searchSteps;
    };

    class EquationSolver
    {
    public:
        virtual ~EquationSolver() = default;
        virtual Solution Solve(const Polynomial& polynomial) const = 0;
    };

    inline void VerifySolution(const Polynomial& polynomial, Solution& solution)
    {
        solution.verified = true;

        for (Complex root : solution.roots)
        {
            if (!isfinite(root.real()) || !isfinite(root.imag()))
            {
                throw gcnew System::OverflowException(L"Вычисленный корень вышел за диапазон double.");
            }

            double residual = polynomial.RelativeResidual(root);

            if (residual > VerificationTolerance)
            {
                solution.verified = false;
            }
        }
    }
}
