#pragma once

#include <QByteArray>
#include <QString>
#include <QList>
#include <QUrl>

enum class BookLookupStatus { Found, NotFound, InvalidResponse };

// ISBN lookup permits a partial bibliographic record for an exact ISBN.
struct BookLookupResult
{
    BookLookupStatus status = BookLookupStatus::InvalidResponse;
    QString title;
    QString author;
};

// Strip display separators and validate the official ISBN checksum.
QString normalizeBookIsbn(const QString &input);
// Select only an edition whose ISBN exactly matches the normalized request.
BookLookupResult parseBookLookupResponse(const QByteArray &json, const QString &isbn);

// A distinct display choice in the text lookup dialog.
struct BookSearchHit
{
    QString title;
    QString author;
};

enum class BookSearchStatus { Found, NotFound, InvalidResponse };

// Search results in the API's original relevance order.
struct BookSearchResult
{
    BookSearchStatus status = BookSearchStatus::InvalidResponse;
    QList<BookSearchHit> matches;
};

// Return an empty URL for an empty query; encode title and author independently.
QUrl makeBookSearchUrl(const QString &title, const QString &author);
// Search a normalized ISBN and request the edition identifiers for exact matching.
QUrl makeIsbnSearchUrl(const QString &isbn);
// Discard unusable results and duplicates without reordering valid matches.
BookSearchResult parseBookSearchResponse(const QByteArray &json);
