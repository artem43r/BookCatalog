/******************************************************************************
* Кодирование и разбор JSON для обмена записями каталога.
******************************************************************************/

#pragma once

#include <QByteArray>
#include <QList>

#include "bookvalidation.h"

namespace CatalogJson {

enum class Status { Ok, InvalidDocument, InvalidBook };

// Возвращаются только проверенные записи; при ошибке частичный пакет не выдаётся.
struct DecodeResult
{
    Status status = Status::Ok;
    QList<Book> books;
    qsizetype failedRow = 0; // Номер строки с единицы при статусе InvalidBook.
};

// Формат версии 1 передаёт поля книги, но не её внутренний ID в SQLite.
QByteArray encode(const QList<Book> &books);

// Документ проверяется целиком до передачи записей в хранилище.
DecodeResult decode(const QByteArray &contents);

} // пространство имён CatalogJson
