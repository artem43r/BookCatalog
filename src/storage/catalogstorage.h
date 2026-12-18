#pragma once

#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <optional>

#include "bookvalidation.h"

namespace CatalogStorage {

// Database operations return data, not dialogs, so the caller chooses how to show errors.
enum class Status { Ok, InvalidBook, MissingBook, DatabaseError };

// The error text is supplied by Qt SQL on failure, not preformatted for a dialog.
struct Result
{
    Status status = Status::Ok;
    QString error;
};

// Ensure the existing connection has a usable books table without replacing it.
Result ensureSchema(QSqlDatabase db);

// Insert the entire batch atomically, or update precisely one existing book by its stable ID.
Result writeBooks(QSqlDatabase db, const QList<Book> &books,
                  std::optional<qint64> bookId = std::nullopt);

// Delete precisely one book; report a stale ID separately from a broken query.
Result deleteBook(QSqlDatabase db, qint64 id);

} // namespace CatalogStorage
