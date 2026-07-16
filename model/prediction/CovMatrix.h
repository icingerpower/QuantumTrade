#ifndef COV_MATRIX_H
#define COV_MATRIX_H

#include <QAbstractTableModel>
#include <QSharedPointer>

#include <vector>

//For each sel pair
//std::vector<double> = n pairs + indicators + functions
//fill pairs for m rows (queue size)
//comppute indicators / functions
// CovMatrix update
// Update rows
// Compture => CovMatrix and lost correlated
// Create predictive model for each variables to predict

class CovMatrix : public QAbstractTableModel
{
    Q_OBJECT

public:
    struct IndCorr{
        int index;
        double corr;
    };
    CovMatrix(const QStringList &varNames);

    QVariant headerData(int section,
                        Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    void update(const std::vector<double> &values);
    void compute();
    QSharedPointer<std::vector<IndCorr>> getMostCorrelated(int colIndex) const;
    double mean(int index) const;
    double covariance(int i, int j) const;

private:
    QStringList m_varNames;
    std::size_t m_nRows;
    std::size_t m_nSamples = 0;
    std::vector<double> m_means;
    std::vector<std::vector<double>> m_m2;  // size = nFeatures_ × nFeatures_
    std::vector<std::vector<double>> m_cov;
    std::vector<std::vector<double>> m_corr;
};

#endif // ACP_H
