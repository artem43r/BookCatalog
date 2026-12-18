#pragma once

#include <QByteArray>
#include <QList>

#include "bookvalidation.h"

namespace CatalogJson {

enum class Status { Ok, InvalidDocument, InvalidBook };

// Contains validated records only; failures never expose a partial batch.
struct DecodeResult
{
    Status status = Status::Ok;
    QList<Book> books;
    qsizetype failedRow = 0; // 1-based when status is InvalidBook.
};

// Version 1 exchanges visible fields, not transient SQLite row IDs.
QByteArray encode(const QList<Book> &books);

// The entire document is validated before any rows are returned for persistence.
DecodeResult decode(const QByteArray &contents);

} // namespace CatalogJson
