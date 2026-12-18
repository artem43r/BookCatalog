#pragma once

// Keep the QSqlTableModel's visible columns and the hidden SQLite ID in schema order.
// The positional UDP/TSV formats use just the four visible book fields.
namespace CatalogColumns {
inline constexpr int TITLE = 0;
inline constexpr int AUTHOR = 1;
inline constexpr int GENRE = 2;
inline constexpr int RATING = 3;
inline constexpr int BOOK_FIELD_COUNT = RATING + 1;
inline constexpr int ID = BOOK_FIELD_COUNT;
} // namespace CatalogColumns
