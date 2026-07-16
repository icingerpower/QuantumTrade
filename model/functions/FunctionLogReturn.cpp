#include "FunctionLogReturn.h"

RECORD_FUNCTION(FunctionLogReturn);

QString FunctionLogReturn::id() const
{
    return "FunctionLogReturn";
}

QString FunctionLogReturn::name() const
{
    return QObject::tr("Log return");
}

QString FunctionLogReturn::description() const
{
    return QObject::tr("return the exponential log");
}

double FunctionLogReturn::transform(double value, double valuePrevious) const
{
    return qLn(value/valuePrevious);
}
