#ifndef REGRESSIONABSTRACT_H
#define REGRESSIONABSTRACT_H

#include <vector>

class RegressionAbstract
{
public:
    virtual ~RegressionAbstract();
    virtual double predict(const std::vector<double> &values) const = 0;
};

#endif // REGRESSIONABSTRACT_H
