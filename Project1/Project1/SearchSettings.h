#pragma once

#include <cmath>
#include <limits>

namespace PolynomialSolver
{
    using namespace std;

    struct SearchSettings
    {
        double left = numeric_limits<double>::quiet_NaN();
        double right = numeric_limits<double>::quiet_NaN();
        double accuracy = 0.000001;
        bool findAll = false;

        void Validate() const
        {
            if (!isfinite(left) || !isfinite(right) || !isfinite(accuracy))
            {
                throw gcnew System::ArgumentException(L"Настройки поиска должны быть конечными числами.");
            }
            if (left >= right)
            {
                throw gcnew System::ArgumentException(L"Левая граница должна быть меньше правой.");
            }
            if (accuracy <= 0)
            {
                throw gcnew System::ArgumentException(L"Точность должна быть больше нуля.");
            }
        }
    };

}
