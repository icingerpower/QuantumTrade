#ifndef REGRESSIONOLS_H
#define REGRESSIONOLS_H

#include <QList>

#include "RegressionAbstract.h"

class CovMatrix;

// Multivariate ordinary least squares fitted directly from a CovMatrix's
// accumulated means/covariances (no need to replay the raw samples): for a
// target index t and predictor indices p1..pk, beta = Sigma_xx^-1 * Sigma_xy
// and intercept = mean_t - beta . mean_x.
class RegressionOLS : public RegressionAbstract
{
public:
    RegressionOLS(
        const CovMatrix &covMatrix,
        int indexToPredict,
        const QList<int> &predictorIndices);

    double predict(const std::vector<double> &values) const override;
    const QList<int> &predictorIndices() const;

private:
    QList<int> m_predictorIndices;
    std::vector<double> m_coefficients;
    double m_intercept;

    static std::vector<double> _solveLinearSystem(
        std::vector<std::vector<double>> a, std::vector<double> b);
};

#endif // REGRESSIONOLS_H
