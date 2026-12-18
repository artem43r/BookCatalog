#pragma once

#include <QSortFilterProxyModel>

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
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override
    {
        const auto *model = sourceModel();
        if (!model)
            return false;
        const auto genre = model->index(row, GENRE_COLUMN, parent).data().toString();
        if (!m_genre.isEmpty() && genre != m_genre)
            return false;
        const auto query = filterRegularExpression();
        for (int column = 0; column <= GENRE_COLUMN; ++column) {
            if (query.match(model->index(row, column, parent).data().toString()).hasMatch())
                return true;
        }
        return false;
    }

private:
    static constexpr int GENRE_COLUMN = 2;
    QString m_genre;
};
