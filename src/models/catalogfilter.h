/******************************************************************************
* Фильтрация каталога по тексту и жанру без изменения записей.
******************************************************************************/

#pragma once

#include <QSortFilterProxyModel>

#include "catalogcolumns.h"

// Совмещает поиск по тексту с фильтром по жанру.
class CatalogFilter : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    // Пустое значение жанра снова разрешает показ всех жанров.
    void setGenre(const QString &genre)
    {
        m_genre = genre;
        invalidate();
    }

protected:
    // Проверяем выбранный жанр, затем ищем буквальное совпадение только по текстовым столбцам.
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
