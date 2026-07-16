#ifndef TRADINGPAIRSSELECTED_H
#define TRADINGPAIRSSELECTED_H

#include "model/readers/VariableAvailablility.h"

#include <QSortFilterProxyModel>

class StreamReaderAbstract;

class TradingPairsSelected : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit TradingPairsSelected(
        const QString &templateId, QObject *parent = nullptr);
    QMultiHash<QString, VariableAvailability> getSelectedVariables() const;
    QMultiHash<QString, VariableAvailability> getSelectedVariablesTraded() const;
    QMultiHash<QString, VariableAvailability> getSelectedVariablesInModel() const;
    bool filterAcceptsRow(int sourceRow,
                          const QModelIndex &sourceParent) const override;
    bool filterAcceptsColumn(int source_column,
                             const QModelIndex &source_parent) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
};

#endif // TRADINGPAIRSSELECTED_H
