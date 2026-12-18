/******************************************************************************
* Поиск в Open Library: поля ответа, параметры запроса и его разбор.
******************************************************************************/

#pragma once

#include <QByteArray>
#include <QString>
#include <QList>
#include <QUrl>

enum class BookLookupStatus { Found, NotFound, InvalidResponse };

// При точном совпадении ISBN допустима неполная библиографическая запись.
struct BookLookupResult
{
    BookLookupStatus status = BookLookupStatus::InvalidResponse;
    QString title;
    QString author;
};

// Удалить разделители и проверить контрольную сумму ISBN.
QString normalizeBookIsbn(const QString &input);
// Выбрать только издание с ISBN, точно совпадающим с нормализованным запросом.
BookLookupResult parseBookLookupResponse(const QByteArray &json, const QString &isbn);

// Один уникальный вариант для выбора в диалоге текстового поиска.
struct BookSearchHit
{
    QString title;
    QString author;
};

enum class BookSearchStatus { Found, NotFound, InvalidResponse };

// Результаты в исходном порядке релевантности, заданном API.
struct BookSearchResult
{
    BookSearchStatus status = BookSearchStatus::InvalidResponse;
    QList<BookSearchHit> matches;
};

// Для пустого запроса вернуть пустой URL; название и автора кодировать отдельно.
QUrl makeBookSearchUrl(const QString &title, const QString &author);
// Искать по нормализованному ISBN и запросить идентификаторы для точного сопоставления.
QUrl makeIsbnSearchUrl(const QString &isbn);
// Пропустить непригодные и повторяющиеся записи, не меняя порядок остальных.
BookSearchResult parseBookSearchResponse(const QByteArray &json);
