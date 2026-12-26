#pragma once

#include <cmath>

#include "EquationSolver.h"

namespace PolynomialSolver
{
    namespace UI
    {
        using namespace std;
        using namespace System;
        using namespace System::Text;

        public ref class ResultFormatter abstract sealed
        {
        private:
            static void AppendSearchStep(StringBuilder^ text, const RootSearchStep& step)
            {
                switch (step.kind)
                {
                case RootSearchKind::Boundary:
                    text->AppendFormat(L"На границе P({0:G12}) = 0.", step.left)->AppendLine();
                    break;
                case RootSearchKind::CriticalPoint:
                    text->AppendFormat(L"В точке разбиения x = {0:G12} производная равна нулю и P(x) ≈ 0.",
                        step.left)->AppendLine();
                    break;
                case RootSearchKind::SignChange:
                    text->AppendFormat(L"На [{0:G12}; {1:G12}] знак меняется с {2} на {3}. Применяем бисекцию.",
                        step.left, step.right, step.leftPositive ? L"+" : L"−", step.leftPositive ? L"−" : L"+")->AppendLine();
                    break;
                }
            }

            static String^ FormatValue(Complex value)
            {
                if (value.imag() == 0)
                {
                    return String::Format(L"{0:G12}", value.real());
                }

                String^ sign = value.imag() < 0 ? L"−" : L"+";
                return String::Format(L"{0:G12} {1} {2:G12}i", value.real(), sign, abs(value.imag()));
            }

        public:
            static String^ Format(const Polynomial& polynomial, const Solution& solution, bool numerical)
            {
                if (solution.kind == SolutionKind::Infinite)
                {
                    return L"Бесконечно много решений.";
                }

                if (solution.kind == SolutionKind::None)
                {
                    if (numerical)
                    {
                        return L"На заданном интервале действительные корни не обнаружены.";
                    }
                    else
                    {
                        return L"Решений нет.";
                    }
                }

                StringBuilder^ text = gcnew StringBuilder();

                if (solution.roots.size() == 1)
                {
                    text->AppendLine(L"Корень:");
                }
                else if (numerical)
                {
                    text->AppendLine(L"Найденные действительные корни:");
                }
                else
                {
                    text->AppendLine(L"Корни:");
                }

                cli::array<String^>^ powers = gcnew cli::array<String^>{L"", L"", L"²", L"³", L"⁴", L"⁵"};
                const vector<double>& coefficients = polynomial.Coefficients();
                for (size_t i = 0; i < solution.roots.size(); ++i)
                {
                    Complex root = solution.roots[i];
                    String^ rootText = FormatValue(root);
                    int number = static_cast<int>(i + 1);
                    if (numerical)
                    {
                        AppendSearchStep(text, solution.searchSteps[i]);
                    }
                    text->AppendFormat(L"x{0} = {1}", number, rootText)->AppendLine();
                    text->AppendFormat(L"  P(x{0}) = ", number);

                    for (int power = polynomial.Degree(); power > 0; --power)
                    {
                        double coefficient = coefficients[polynomial.Degree() - power];
                        text->AppendFormat(L"({0:G12})·({1}){2} + ", coefficient, rootText, powers[power]);
                    }
                    text->AppendFormat(L"({0:G12})", coefficients.back());
                    Complex value = root.imag() == 0 ? Complex(polynomial.Evaluate(root.real()), 0) : polynomial.Evaluate(root);
                    if (isfinite(value.real()) && isfinite(value.imag()))
                    {
                        text->Append(L" ≈ ")->AppendLine(FormatValue(value));
                    }
                    else
                    {
                        text->AppendLine(L" (значение вне диапазона чисел)");
                    }
                }

                if (!solution.verified)
                {
                    text->AppendLine(L"Для уточнения корней уменьшите допустимую погрешность.");
                }

                return text->ToString();
            }
        };
    }
}
