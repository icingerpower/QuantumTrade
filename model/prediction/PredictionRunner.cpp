#include <cmath>
#include <deque>

#include "model/TradingPairsSelected.h"
#include "model/TemplateParamsSelected.h"
#include "model/TemplateParams.h"
#include "model/IndicatorsSelected.h"
#include "model/Functions.h"
#include "model/functions/FunctionAbstract.h"
#include "model/indicators/IndicatorAbstract.h"
#include "model/pairs/VariableAbstract.h"
#include "CovMatrix.h"
#include "RegressionOLS.h"

#include "PredictionRunner.h"

PredictionRunner::PredictionRunner(const QString &templateId)
{
    m_templateId = templateId;
}

void PredictionRunner::compute()
{
    TradingPairsSelected tradingPairs{m_templateId};
    TemplateParamsSelected params{m_templateId};
    IndicatorsSelected indicators{m_templateId};
    Functions functions{m_templateId};

    const QStringList valueTypes{
                           VariableAbstract::TYPE_VALUE_OPEN.id
                           , VariableAbstract::TYPE_VALUE_MAX.id
                           , VariableAbstract::TYPE_VALUE_MIN.id
                           , VariableAbstract::TYPE_VALUE_CLOSE.id
                           , VariableAbstract::TYPE_VALUE_VOLUME.id};
    const int colIndexOpen = 0;
    const int colIndexHigh = 1;
    const int colIndexLow = 2;
    const int colIndexClose = 3;
    const int colIndexVolume = 4;
    const QStringList valueTypeFunctions{
                           VariableAbstract::TYPE_VALUE_MAX.id
                           , VariableAbstract::TYPE_VALUE_CLOSE.id
                           , VariableAbstract::TYPE_VALUE_VOLUME.id};
    const QString &targetValueTypeId = VariableAbstract::TYPE_VALUE_MAX.id;

    const auto &selFunctionIds = functions.getFunctionIds();
    const auto &selFunctionNames = functions.getFunctionNames();
    const auto &selIndicatorIds = indicators.getSelectedIndicatorIds();
    const auto &selIndicatorNames = indicators.getSelectedIndicatorNames();
    const auto *tick = params.getTick();
    int nDays = params.getValue(TemplateParams::PARAM_DAYS_DATA).toInt();
    int nMostCorrelated = params.getValue(TemplateParams::PARAM_PCA_N_COMPONENTS).toInt();
    const auto &selVariablesTraded = tradingPairs.getSelectedVariablesTraded();
    const auto &selVariablesInModel = tradingPairs.getSelectedVariablesInModel();
    const auto &symbols = selVariablesInModel.uniqueKeys();

    auto getIdSymbolType = [](const QString &symbol, const QString &type) -> QString {
        return symbol + "_" + type;
    };
    auto getIdSymbolIndicator = [](const QString &symbol, const QString &indicatorId) -> QString {
        return symbol + "_" + indicatorId;
    };
    auto getIdSymbolTypeFunction = [](const QString &symbol, const QString &type, const QString &function) -> QString {
        return symbol + "_" + type + "_" + function;
    };

    // Resolve each selected indicator once, along with the window size (number of
    // past bars) it needs; we run it with its first/default parameter set, since
    // there is no UI yet to pick a specific variant (e.g. RSI-7 vs RSI-14).
    QHash<QString, const IndicatorAbstract *> indicatorById;
    QHash<QString, QMap<QString, QVariant>> indicatorParamsById;
    int maxIndicatorWindow = 1;
    for (const auto &indicatorId : selIndicatorIds)
    {
        const auto *indicator = IndicatorAbstract::getIndicator(indicatorId);
        if (!indicator)
        {
            continue;
        }
        const auto &possibleParams = indicator->possibleParams();
        const auto &defaultParams = possibleParams.isEmpty()
            ? QMap<QString, QVariant>{}
            : possibleParams.first();
        indicatorById[indicatorId] = indicator;
        indicatorParamsById[indicatorId] = defaultParams;
        maxIndicatorWindow = qMax(
            maxIndicatorWindow,
            defaultParams.value(IndicatorAbstract::PAR_ID_SIZE_SAMPLE).toInt());
    }

    for (auto itTraded = selVariablesTraded.begin();
         itTraded != selVariablesTraded.end(); ++itTraded)
    {
        const auto &tradedSymbol = itTraded.key();
        VariableAbstract *tradedVariable = itTraded.value().variable;

        // 1) Merge the date range needed: the traded symbol plus every symbol
        // used as input, clamped to the last nDays.
        QDateTime dateTimeStart = tradedVariable->readDateTimeStart(*tick);
        QDateTime dateTimeEnd = tradedVariable->readDateTimeEnd(*tick);
        for (const auto &symbol : symbols)
        {
            const auto &variableAvailability = selVariablesInModel[symbol];
            dateTimeStart = qMin(dateTimeStart, variableAvailability.variable->readDateTimeStart(*tick));
            dateTimeEnd = qMax(dateTimeEnd, variableAvailability.variable->readDateTimeEnd(*tick));
        }
        if (!dateTimeStart.isValid() || !dateTimeEnd.isValid())
        {
            continue;
        }
        if (dateTimeStart.daysTo(dateTimeEnd) > nDays)
        {
            dateTimeStart = dateTimeEnd.addDays(-nDays);
        }

        // 2) Fetch raw OHLCV series once per symbol (traded + in-model), instead of
        // querying the database date by date. Keep the QSharedPointer itself alive
        // for the rest of the loop body: dereferencing a temporary QSharedPointer
        // into a reference does NOT extend its pointee's lifetime.
        const auto tradedSeriesPtr
            = tradedVariable->readData(*tick, targetValueTypeId, dateTimeStart, dateTimeEnd);
        const QMap<QDateTime, double> &tradedSeries = *tradedSeriesPtr;

        QHash<QString, QHash<QString, QMap<QDateTime, double>>> symbolData;
        for (const auto &symbol : symbols)
        {
            const auto &variableAvailability = selVariablesInModel[symbol];
            symbolData[symbol] = *variableAvailability.variable->readData(
                *tick, valueTypes, dateTimeStart, dateTimeEnd);
        }

        // 3) For every in-model symbol, walk its own bars in chronological order to
        // derive the indicator and function-transformed series that feed the model.
        // A row is only ever built from dates that actually have a full bar; NaNs
        // (e.g. an indicator that hasn't filled its window yet) are left as-is and
        // filtered out when the aligned rows are assembled below.
        QHash<QString, QMap<QDateTime, double>> seriesByVarId;
        seriesByVarId[tradedSymbol] = tradedSeries;
        for (const auto &symbol : symbols)
        {
            const auto &openSeries = symbolData[symbol].value(VariableAbstract::TYPE_VALUE_OPEN.id);
            const auto &highSeries = symbolData[symbol].value(VariableAbstract::TYPE_VALUE_MAX.id);
            const auto &lowSeries = symbolData[symbol].value(VariableAbstract::TYPE_VALUE_MIN.id);
            const auto &closeSeries = symbolData[symbol].value(VariableAbstract::TYPE_VALUE_CLOSE.id);
            const auto &volumeSeries = symbolData[symbol].value(VariableAbstract::TYPE_VALUE_VOLUME.id);

            std::deque<std::vector<double>> window;
            QHash<QString, QMap<QDateTime, double>> indicatorSeries;
            for (auto itDate = closeSeries.constBegin(); itDate != closeSeries.constEnd(); ++itDate)
            {
                const QDateTime &date = itDate.key();
                if (!openSeries.contains(date) || !highSeries.contains(date)
                    || !lowSeries.contains(date) || !volumeSeries.contains(date))
                {
                    continue;
                }
                std::vector<double> bar(5);
                bar[colIndexOpen] = openSeries.value(date);
                bar[colIndexHigh] = highSeries.value(date);
                bar[colIndexLow] = lowSeries.value(date);
                bar[colIndexClose] = itDate.value();
                bar[colIndexVolume] = volumeSeries.value(date);
                window.push_back(bar);
                while (static_cast<int>(window.size()) > maxIndicatorWindow)
                {
                    window.pop_front();
                }
                for (const auto &indicatorId : selIndicatorIds)
                {
                    const auto *indicator = indicatorById.value(indicatorId);
                    if (!indicator)
                    {
                        continue;
                    }
                    indicatorSeries[indicatorId][date] = indicator->compute(
                        window, colIndexLow, colIndexHigh, colIndexOpen,
                        colIndexClose, colIndexVolume, tick,
                        indicatorParamsById.value(indicatorId));
                }
            }
            for (const auto &indicatorId : selIndicatorIds)
            {
                seriesByVarId[getIdSymbolIndicator(symbol, indicatorId)] = indicatorSeries.value(indicatorId);
            }

            for (const auto &valueTypeFunction : valueTypeFunctions)
            {
                const auto &rawSeries = symbolData[symbol].value(valueTypeFunction);
                for (int j = 0; j < selFunctionIds.size(); ++j)
                {
                    const auto *function = FunctionAbstract::getFunction(selFunctionIds[j]);
                    if (!function)
                    {
                        continue;
                    }
                    QMap<QDateTime, double> transformed;
                    bool hasPrevious = false;
                    double previousValue = 0.0;
                    for (auto itValue = rawSeries.constBegin(); itValue != rawSeries.constEnd(); ++itValue)
                    {
                        if (hasPrevious)
                        {
                            transformed[itValue.key()] = function->transform(itValue.value(), previousValue);
                        }
                        previousValue = itValue.value();
                        hasPrevious = true;
                    }
                    seriesByVarId[getIdSymbolTypeFunction(symbol, valueTypeFunction, selFunctionIds[j])] = transformed;
                }
            }

            for (const auto &valueType : valueTypes)
            {
                seriesByVarId[getIdSymbolType(symbol, valueType)] = symbolData[symbol].value(valueType);
            }
        }

        // 4) Assemble the ordered variable list: traded target, then per-symbol raw
        // values, indicators and function-transformed values.
        QStringList allVarNames;
        QStringList allVarIds;
        auto initTraded = [&]{
            allVarNames << tradedSymbol;
            allVarIds << tradedSymbol;
        };
        auto initSymbols = [&] {
            for (const auto &symbol : symbols)
            {
                for (const auto &valueType : valueTypes)
                {
                    allVarNames << symbol + " (" + valueType + ")";
                    allVarIds << getIdSymbolType(symbol, valueType);
                }
            }
        };
        auto initIndicators = [&] {
            for (const auto &symbol : symbols)
            {
                for (int j = 0; j < selIndicatorIds.size(); ++j)
                {
                    allVarNames << symbol + " " + selIndicatorNames[j];
                    allVarIds << getIdSymbolIndicator(symbol, selIndicatorIds[j]);
                }
            }
        };
        auto initFunctions = [&] {
            for (const auto &symbol : symbols)
            {
                for (const auto &valueTypeFunction : valueTypeFunctions)
                {
                    for (int j = 0; j < selFunctionIds.size(); ++j)
                    {
                        allVarNames << symbol + " " + valueTypeFunction + " " + selFunctionNames[j];
                        allVarIds << getIdSymbolTypeFunction(symbol, valueTypeFunction, selFunctionIds[j]);
                    }
                }
            }
        };
        initInOrder(initTraded, initSymbols, initIndicators, initFunctions);

        // 5) Walk the traded symbol's own dates and build one aligned row per date;
        // a row missing any column, or with a not-yet-defined (NaN) value anywhere,
        // is skipped rather than fed into the covariance update.
        CovMatrix covMatrix{allVarNames};
        std::vector<double> row(allVarIds.size());
        for (auto itDate = tradedSeries.constBegin(); itDate != tradedSeries.constEnd(); ++itDate)
        {
            const QDateTime &date = itDate.key();
            bool rowValid = true;
            for (int col = 0; col < allVarIds.size(); ++col)
            {
                const auto &series = seriesByVarId.value(allVarIds[col]);
                auto itValue = series.constFind(date);
                if (itValue == series.constEnd() || std::isnan(itValue.value()))
                {
                    rowValid = false;
                    break;
                }
                row[col] = itValue.value();
            }
            if (rowValid)
            {
                covMatrix.update(row);
            }
        }
        covMatrix.compute();

        // 6) Fit an OLS regression of the traded value (column 0) against the N
        // most correlated other variables.
        const auto &mostCorrelated = covMatrix.getMostCorrelated(0);
        QList<int> predictorIndices;
        for (const auto &indCorr : *mostCorrelated)
        {
            predictorIndices << indCorr.index;
            if (predictorIndices.size() >= nMostCorrelated)
            {
                break;
            }
        }
        if (!predictorIndices.isEmpty())
        {
            m_regressions[tradedSymbol]
                = QSharedPointer<RegressionOLS>::create(covMatrix, 0, predictorIndices);
        }
    }
}

QSharedPointer<RegressionOLS> PredictionRunner::getRegression(const QString &tradedSymbol) const
{
    return m_regressions.value(tradedSymbol);
}

void PredictionRunner::initInOrder(
    std::function<void ()> initTraded
    , std::function<void ()> initSymbols
    , std::function<void ()> initIndicators
    , std::function<void ()> initFunctions)
{
    initTraded();
    initSymbols();
    initIndicators();
    initFunctions();
}
