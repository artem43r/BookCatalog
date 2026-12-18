#pragma once

#include <QSortFilterProxyModel>

#include "catalogcolumns.h"

// Combines literal text filtering with the selected genre.
class CatalogFilter : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    // An empty genre makes all genres eligible again.
    void setGenre(const QString &genre)
    {
        m_genre = genre;
        invalidate();
    }

protected:
    // Require the selected genre, then match the literal search across text columns only.
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override
    {
        const auto *model = sourceModel();
        if (!model)
            return false;
        const auto genre = model->index(row, CatalogColumns::GENRE, parent).data().toString();
        if (!m_genre.isEmpty() && genre != m_genre)
            return false;
        const auto query = filterRegularExpression();
        for (int column = CatalogColumns::TITLE; column <= CatalogColumns::GENRE; ++column) {
            if (query.match(model->index(row, column, parent).data().toString()).hasMatch())
                return true;
        }
        return false;
    }

private:
    QString m_genre;
};
