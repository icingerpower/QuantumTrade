#ifndef PREDICTIONRUNNER_H
#define PREDICTIONRUNNER_H

#include <QHash>
#include <QSharedPointer>
#include <QString>
#include <functional>

class RegressionOLS;

class PredictionRunner
{
public:
    PredictionRunner(const QString &templateId);
    void compute();
    QSharedPointer<RegressionOLS> getRegression(const QString &tradedSymbol) const;
    static void initInOrder(
        std::function<void()> initTraded
        , std::function<void()> initSymbols
        , std::function<void()> initIndicators
        , std::function<void()> initFunctions);

private:
    QString m_templateId;
    QHash<QString, QSharedPointer<RegressionOLS>> m_regressions;
};

#endif // PREDICTIONRUNNER_H
