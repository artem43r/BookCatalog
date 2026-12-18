#pragma once

#include <QSortFilterProxyModel>

// Combines literal text filtering with the selected genre.
class CatalogFilter : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    void setGenre(const QString &genre)
    {
        m_genre = genre;
        invalidate();
    }

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override
    {
        const auto genre = sourceModel()->index(row, 2, parent).data().toString();
        if (!m_genre.isEmpty() && genre != m_genre)
            return false;
        const auto query = filterRegularExpression();
        for (int column = 0; column < 3; ++column) {
            if (query.match(sourceModel()->index(row, column, parent).data().toString()).hasMatch())
                return true;
        }
        return false;
    }

private:
    QString m_genre;
};
