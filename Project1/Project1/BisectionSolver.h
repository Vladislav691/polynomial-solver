#pragma once

#include <cmath>
#include "SearchSettings.h"
#include "EquationSolver.h"

namespace PolynomialSolver
{
    class BisectionSolver final : public EquationSolver
    {
    public:
        explicit BisectionSolver(SearchSettings settings)
            : settings_(settings)
        {
            settings_.Validate();
        }

        Solution Solve(const Polynomial& polynomial) const override
        {
            if (polynomial.Coefficients()[0] == 0)
            {
                throw gcnew System::ArgumentException(
                    L"Численный поиск требует ненулевой старший коэффициент.");
            }
            return FindRoots(polynomial, settings_.findAll, settings_.accuracy);
        }

    private:
        SearchSettings settings_;

        vector<double> CriticalPoints(const Polynomial& polynomial) const
        {
            const int degree = polynomial.Degree();
            if (degree == 1)
            {
                return {};
            }

            const vector<double>& coefficients = polynomial.Coefficients();
            if (degree == 2)
            {
                const double point = (-coefficients[1] / 2) / coefficients[0];
                if (point > settings_.left && point < settings_.right)
                {
                    return {point};
                }
                return {};
            }

            double scale = 1;
            for (int i = 0; i < degree; ++i)
            {
                if (abs(coefficients[i]) > numeric_limits<double>::max() / degree)
                {
                    scale = 1.0 / degree;
                    break;
                }
            }
            vector<double> derivative;
            for (int i = 0; i < degree; ++i)
            {
                derivative.push_back(coefficients[i] * (scale * (degree - i)));
            }

            // Точки разбиения уточняем до предела double, независимо от точности корней.
            Solution stationary = FindRoots(Polynomial(derivative), true, 0);
            vector<double> points;
            for (Complex root : stationary.roots)
            {
                if (root.real() > settings_.left && root.real() < settings_.right)
                {
                    points.push_back(root.real());
                }
            }
            return points;
        }

        Solution FindRoots(const Polynomial& polynomial, bool findAll, double accuracy) const
        {
            Solution result;
            double left = settings_.left;
            double leftValue = CheckedValue(polynomial, left);
            if (leftValue == 0)
            {
                AddRoot(result, left, {RootSearchKind::Boundary, left, left});
                if (!findAll)
                {
                    return result;
                }
            }

            vector<double> points = CriticalPoints(polynomial);
            points.push_back(settings_.right);
            for (double right : points)
            {
                double rightValue = CheckedValue(polynomial, right);
                const bool atBoundary = right == settings_.right;
                if (!atBoundary && abs(rightValue) <= EvaluationRoundoff(polynomial, right))
                {
                    rightValue = 0;
                }
                if (OppositeSigns(leftValue, rightValue))
                {
                    double root = Refine(polynomial, left, right, leftValue, accuracy);
                    AddRoot(result, root, {RootSearchKind::SignChange, left, right, leftValue > 0});
                }
                else if (rightValue == 0)
                {
                    RootSearchKind kind = atBoundary ? RootSearchKind::Boundary : RootSearchKind::CriticalPoint;
                    AddRoot(result, right, {kind, right, right});
                }
                if (!findAll && !result.roots.empty())
                {
                    break;
                }
                left = right;
                leftValue = rightValue;
            }
            if (result.roots.empty())
            {
                result.kind = SolutionKind::None;
            }
            return result;
        }

        static double EvaluationRoundoff(const Polynomial& polynomial, double x)
        {
            // Оценка округления схемы Горнера для проверки P(x) в корне производной.
            const double errorFactor = polynomial.Degree() * numeric_limits<double>::epsilon();
            double bound = 0;
            for (double coefficient : polynomial.Coefficients())
            {
                bound = bound * abs(x) + errorFactor * abs(coefficient);
            }
            if (!isfinite(bound))
            {
                throw gcnew System::OverflowException(L"Переполнение при оценке значения полинома.");
            }
            return bound;
        }

        static double Refine(const Polynomial& polynomial, double left, double right,
                             double leftValue, double accuracy)
        {
            while (true)
            {
                const double middle = left / 2 + right / 2;
                const double value = CheckedValue(polynomial, middle);
                if (value == 0)
                {
                    return middle;
                }
                if (right / 2 - left / 2 <= accuracy)
                {
                    return middle;
                }
                if (middle == left || middle == right)
                {
                    if (accuracy == 0)
                    {
                        return abs(leftValue) <= abs(CheckedValue(polynomial, right)) ? left : right;
                    }
                    throw gcnew System::InvalidOperationException(
                        L"Заданная точность недостижима в double. Увеличьте допустимую погрешность.");
                }
                if (OppositeSigns(leftValue, value))
                {
                    right = middle;
                }
                else
                {
                    left = middle;
                    leftValue = value;
                }
            }
        }

        static void AddRoot(Solution& result, double root, RootSearchStep step)
        {
            if (result.roots.empty() || result.roots.back().real() != root)
            {
                result.roots.push_back(Complex(root, 0));
                result.searchSteps.push_back(step);
            }
        }

        static bool OppositeSigns(double left, double right)
        {
            return (left < 0 && right > 0) || (left > 0 && right < 0);
        }

        static double CheckedValue(const Polynomial& polynomial, double x)
        {
            const double value = polynomial.Evaluate(x);
            if (!isfinite(value))
            {
                throw gcnew System::OverflowException(
                    L"Переполнение при вычислении полинома. Уменьшите диапазон или масштаб коэффициентов.");
            }
            return value;
        }
    };
}
