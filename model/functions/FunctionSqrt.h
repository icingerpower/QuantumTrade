#ifndef FUNCTIONSQRT_H
#define FUNCTIONSQRT_H

#include "FunctionAbstract.h"

class FunctionSqrt : public FunctionAbstract
{
public:
    QString id() const override;
    QString name() const override;
    QString description() const override;
    double transform(double value, double valuePrevious) const override;
};

#endif // FUNCTIONSQRT_H
