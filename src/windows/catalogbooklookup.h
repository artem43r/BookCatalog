#pragma once

#include <QByteArray>
#include <QString>

enum class BookLookupStatus { Found, NotFound, InvalidResponse };

struct BookLookupResult
{
    BookLookupStatus status = BookLookupStatus::InvalidResponse;
    QString title;
    QString author;
};

QString normalizeBookIsbn(const QString &input);
BookLookupResult parseBookLookupResponse(const QByteArray &json, const QString &isbn);
