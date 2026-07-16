#ifndef FUNCTIONPERCENTAGE_H
#define FUNCTIONPERCENTAGE_H

#include "FunctionAbstract.h"

class FunctionPercentage : public FunctionAbstract
{
public:
    QString id() const override;
    QString name() const override;
    QString description() const override;
    double transform(double value, double valuePrevious) const override;
};

#endif // FUNCTIONPERCENTAGE_H
