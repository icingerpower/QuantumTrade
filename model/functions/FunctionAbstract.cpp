#include "FunctionAbstract.h"

QList<const FunctionAbstract *> FunctionAbstract::ALL_FUNCTIONS;

FunctionAbstract::Recorder::Recorder(const FunctionAbstract *function)
{
    ALL_FUNCTIONS << function;
    std::sort(ALL_FUNCTIONS.begin(), ALL_FUNCTIONS.end());
}

const QList<const FunctionAbstract *> &FunctionAbstract::allFunctions()
{
    return ALL_FUNCTIONS;
}

const FunctionAbstract *FunctionAbstract::getFunction(const QString &id)
{
    static QHash<QString, const FunctionAbstract *> id_function
        = []() -> QHash<QString, const FunctionAbstract *> {
        QHash<QString, const FunctionAbstract *> _id_function;
        for (const auto &function : ALL_FUNCTIONS)
        {
            _id_function[function->id()] = function;
        }
        return _id_function;
    }();
    return id_function[id];
}
