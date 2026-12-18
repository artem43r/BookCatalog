/******************************************************************************
* Индексы столбцов, общие для таблицы, фильтра и обмена данными.
******************************************************************************/

#pragma once

// Видимые столбцы QSqlTableModel и скрытый ID идут в порядке схемы SQLite.
// В позиционных форматах UDP и TSV передаются только четыре поля книги.
namespace CatalogColumns {
inline constexpr int TITLE = 0;
inline constexpr int AUTHOR = 1;
inline constexpr int GENRE = 2;
inline constexpr int RATING = 3;
inline constexpr int BOOK_FIELD_COUNT = RATING + 1;
inline constexpr int ID = BOOK_FIELD_COUNT;
} // пространство имён CatalogColumns
