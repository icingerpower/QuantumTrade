#include "CovMatrix.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

CovMatrix::CovMatrix(const QStringList &varNames)
{
    m_varNames = varNames;
    m_nRows = varNames.size();
    std::vector<double> emptyVector(m_nRows, 0.0);
    m_means.resize(m_nRows, 0.0);
    m_m2.resize(m_nRows, emptyVector);
    m_cov.resize(m_nRows, emptyVector);
    m_corr.resize(m_nRows, emptyVector);
}

QVariant CovMatrix::headerData(
    int section, Qt::Orientation orientation, int role) const
{
    if (role == Qt::DisplayRole)
    {
        return m_varNames[section];
    }
    return QVariant{};
}

int CovMatrix::rowCount(const QModelIndex &) const
{
    return m_nRows;
}

int CovMatrix::columnCount(const QModelIndex &) const
{
    return m_nRows;
}

QVariant CovMatrix::data(const QModelIndex &index, int role) const
{
    if (role == Qt::EditRole || role == Qt::DisplayRole)
    {
        return m_corr[index.row()][index.column()];
    }
    return QVariant{};
}

void CovMatrix::update(const std::vector<double> &values)
{
    const std::size_t n = m_means.size();
    if (values.size() != n)
    {
        throw std::invalid_argument("CovMatrix::update: value vector size mismatch");
    }

    // 1) online mean and M2 update (Welford's multivariate)
    std::size_t n1 = m_nSamples + 1;
    std::vector<double> delta(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        delta[i] = values[i] - m_means[i];
        m_means[i] += delta[i] / static_cast<double>(n1);
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        for (std::size_t j = 0; j < n; ++j)
        {
            m_m2[i][j] += delta[i] * (values[j] - m_means[j]);
        }
    }
    m_nSamples = n1;
}

void CovMatrix::compute()
{
    if (m_nSamples < 2)
    {
        // Not enough data to compute covariance
        return;
    }

    const double inv = 1.0 / static_cast<double>(m_nSamples - 1);
    const std::size_t n = m_means.size();

    // Build covariance matrix
    for (std::size_t i = 0; i < n; ++i)
    {
        for (std::size_t j = 0; j < n; ++j)
        {
            m_cov[i][j] = m_m2[i][j] * inv;
        }
    }

    // Compute correlation matrix
    std::vector<double> stddev(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        stddev[i] = std::sqrt(m_cov[i][i]);
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        for (std::size_t j = 0; j < n; ++j)
        {
            double denom = stddev[i] * stddev[j];
            m_corr[i][j] = (denom > 0.0 ? m_cov[i][j] / denom : 0.0);
        }
    }
    emit dataChanged(index(0, 0), index(m_nRows-1, m_nRows-1));
}

QSharedPointer<std::vector<CovMatrix::IndCorr>> CovMatrix::getMostCorrelated(int colIndex) const
{
    const std::size_t n = m_corr.size();
    if (colIndex < 0 || static_cast<std::size_t>(colIndex) >= n)
    {
        throw std::out_of_range("CovMatrix::getMostCorrelated: colIndex out of range");
    }

    // Gather all correlations except self
    auto result = QSharedPointer<std::vector<IndCorr>>::create();
    result->reserve(n - 1);
    for (std::size_t j = 0; j < n; ++j)
    {
        if (static_cast<std::size_t>(colIndex) == j) continue;
        result->push_back(IndCorr{static_cast<int>(j), m_corr[colIndex][j]});
    }

    // Sort by absolute correlation descending
    std::sort(result->begin(), result->end(),
              [](const IndCorr &a, const IndCorr &b)
              {
                  return std::fabs(a.corr) > std::fabs(b.corr);
              });

    return result;
}

double CovMatrix::mean(int index) const
{
    return m_means[index];
}

double CovMatrix::covariance(int i, int j) const
{
    return m_cov[i][j];
}
