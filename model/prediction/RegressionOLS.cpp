#include "RegressionOLS.h"

#include <cmath>

#include "CovMatrix.h"

RegressionOLS::RegressionOLS(
    const CovMatrix &covMatrix,
    int indexToPredict,
    const QList<int> &predictorIndices)
    : m_predictorIndices(predictorIndices)
{
    const int k = m_predictorIndices.size();
    std::vector<std::vector<double>> sigmaXX(k, std::vector<double>(k, 0.0));
    std::vector<double> sigmaXY(k, 0.0);
    for (int i = 0; i < k; ++i)
    {
        for (int j = 0; j < k; ++j)
        {
            sigmaXX[i][j] = covMatrix.covariance(
                m_predictorIndices[i], m_predictorIndices[j]);
        }
        sigmaXY[i] = covMatrix.covariance(m_predictorIndices[i], indexToPredict);
    }

    m_coefficients = _solveLinearSystem(sigmaXX, sigmaXY);

    m_intercept = covMatrix.mean(indexToPredict);
    for (int i = 0; i < k; ++i)
    {
        m_intercept -= m_coefficients[i] * covMatrix.mean(m_predictorIndices[i]);
    }
}

double RegressionOLS::predict(const std::vector<double> &values) const
{
    double result = m_intercept;
    for (int i = 0; i < m_predictorIndices.size(); ++i)
    {
        result += m_coefficients[i] * values[i];
    }
    return result;
}

const QList<int> &RegressionOLS::predictorIndices() const
{
    return m_predictorIndices;
}

std::vector<double> RegressionOLS::_solveLinearSystem(
    std::vector<std::vector<double>> a, std::vector<double> b)
{
    const int n = static_cast<int>(b.size());
    for (int col = 0; col < n; ++col)
    {
        int pivotRow = col;
        double pivotValue = std::fabs(a[col][col]);
        for (int row = col + 1; row < n; ++row)
        {
            if (std::fabs(a[row][col]) > pivotValue)
            {
                pivotRow = row;
                pivotValue = std::fabs(a[row][col]);
            }
        }
        if (pivotValue < 1e-9)
        {
            // Near-singular column (predictors too collinear): damp the
            // diagonal instead of dividing by ~0, to keep the fit stable.
            a[col][col] += 1e-9;
        }
        else if (pivotRow != col)
        {
            std::swap(a[pivotRow], a[col]);
            std::swap(b[pivotRow], b[col]);
        }

        const double pivot = a[col][col];
        for (int row = col + 1; row < n; ++row)
        {
            const double factor = a[row][col] / pivot;
            for (int c = col; c < n; ++c)
            {
                a[row][c] -= factor * a[col][c];
            }
            b[row] -= factor * b[col];
        }
    }

    std::vector<double> x(n, 0.0);
    for (int row = n - 1; row >= 0; --row)
    {
        double sum = b[row];
        for (int c = row + 1; c < n; ++c)
        {
            sum -= a[row][c] * x[c];
        }
        x[row] = sum / a[row][row];
    }
    return x;
}
