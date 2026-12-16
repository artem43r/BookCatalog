#pragma once

#include <QByteArray>
#include <QString>
#include <QList>
#include <QUrl>

enum class BookLookupStatus { Found, NotFound, InvalidResponse };

struct BookLookupResult
{
    BookLookupStatus status = BookLookupStatus::InvalidResponse;
    QString title;
    QString author;
};

QString normalizeBookIsbn(const QString &input);
BookLookupResult parseBookLookupResponse(const QByteArray &json, const QString &isbn);

struct BookSearchHit
{
    QString title;
    QString author;
};

enum class BookSearchStatus { Found, NotFound, InvalidResponse };

struct BookSearchResult
{
    BookSearchStatus status = BookSearchStatus::InvalidResponse;
    QList<BookSearchHit> matches;
};

QUrl makeBookSearchUrl(const QString &title, const QString &author);
BookSearchResult parseBookSearchResponse(const QByteArray &json);
