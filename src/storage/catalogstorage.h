/******************************************************************************
* Операции с SQLite для сохранения, изменения и удаления книг.
******************************************************************************/

#pragma once

#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <optional>

#include "bookvalidation.h"

namespace CatalogStorage {

// Операции базы возвращают результат, а оформление ошибок остаётся за вызывающим кодом.
enum class Status { Ok, InvalidBook, MissingBook, DatabaseError };

// При сбое возвращается исходный текст Qt SQL, без оформления для диалога.
struct Result
{
    Status status = Status::Ok;
    QString error;
};

// Убедиться, что в открытом соединении есть таблица books, не заменяя её.
Result ensureSchema(QSqlDatabase db);

// Вставить весь пакет одной транзакцией или изменить одну книгу по её постоянному ID.
Result writeBooks(QSqlDatabase db, const QList<Book> &books,
                  std::optional<qint64> bookId = std::nullopt);

// Удалить одну книгу; отличать отсутствующий ID от ошибки SQL.
Result deleteBook(QSqlDatabase db, qint64 id);

} // пространство имён CatalogStorage
