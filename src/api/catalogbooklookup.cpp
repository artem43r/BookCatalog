#include "catalogbooklookup.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QUrlQuery>
#include <algorithm>

namespace {
QString usableText(const QJsonValue &value)
{
    const QString text = value.toString().simplified();
    return text.contains(QChar(u'\0')) ? QString() : text;
}

QString usableAuthors(const QJsonArray &values)
{
    QStringList authors;
    for (const auto item : values) {
        const auto author = usableText(item);
        if (!author.isEmpty() && !authors.contains(author))
            authors.append(author);
    }
    return authors.join(QStringLiteral(", "));
}
}

QString normalizeBookIsbn(const QString &input)
{
    QString isbn;
    for (QChar ch : input) {
        if (ch.isSpace() || ch == QLatin1Char('-'))
            continue;
        isbn += ch == QLatin1Char('x') ? QLatin1Char('X') : ch;
        if (isbn.size() > 13)
            return {};
    }

    const bool isbn10 = isbn.size() == 10;
    if (!isbn10 && (isbn.size() != 13
        || (!isbn.startsWith(QStringLiteral("978")) && !isbn.startsWith(QStringLiteral("979")))))
        return {};

    int sum = 0;
    for (qsizetype i = 0; i < isbn.size(); ++i) {
        const auto ch = isbn.at(i).unicode();
        int digit;
        if (isbn10 && i == 9 && ch == 'X')
            digit = 10;
        else if (ch >= '0' && ch <= '9')
            digit = ch - '0';
        else
            return {};
        sum += digit * (isbn10 ? 10 - int(i) : (i % 2 == 0 ? 1 : 3));
    }
    return sum % (isbn10 ? 11 : 10) == 0 ? isbn : QString();
}

BookLookupResult parseBookLookupResponse(const QByteArray &json, const QString &isbn)
{
    const auto docs = QJsonDocument::fromJson(json).object().value(QStringLiteral("docs"));
    if (!docs.isArray() || isbn.isEmpty())
        return {};

    bool matched = false;
    for (const auto doc : docs.toArray()) {
        if (!doc.isObject())
            return {};
        const auto object = doc.toObject();
        bool exact = false;
        for (const auto identifier : object.value(QStringLiteral("isbn")).toArray()) {
            if (normalizeBookIsbn(identifier.toString()) == isbn) {
                exact = true;
                break;
            }
        }
        if (!exact)
            continue;
        matched = true;

        const QString title = usableText(object.value(QStringLiteral("title")));
        const QString author = usableAuthors(object.value(QStringLiteral("author_name")).toArray());
        if (!title.isEmpty() || !author.isEmpty())
            return {BookLookupStatus::Found, title, author};
    }
    return {matched ? BookLookupStatus::InvalidResponse : BookLookupStatus::NotFound, {}, {}};
}

QUrl makeBookSearchUrl(const QString &title, const QString &author)
{
    const QString name = title.simplified();
    const QString writer = author.simplified();
    if (name.isEmpty() && writer.isEmpty())
        return {};

    QUrl url(QStringLiteral("https://openlibrary.org/search.json"));
    QUrlQuery query;
    if (!name.isEmpty())
        query.addQueryItem(QStringLiteral("title"), QString::fromLatin1(QUrl::toPercentEncoding(name)));
    if (!writer.isEmpty())
        query.addQueryItem(QStringLiteral("author"), QString::fromLatin1(QUrl::toPercentEncoding(writer)));
    query.addQueryItem(QStringLiteral("fields"), QStringLiteral("title,author_name"));
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("8"));
    url.setQuery(query);
    return url;
}

BookSearchResult parseBookSearchResponse(const QByteArray &json)
{
    const auto docs = QJsonDocument::fromJson(json).object().value(QStringLiteral("docs"));
    if (!docs.isArray())
        return {};
    if (docs.toArray().isEmpty())
        return {BookSearchStatus::NotFound, {}};

    QList<BookSearchHit> matches;
    for (const auto doc : docs.toArray()) {
        const auto object = doc.toObject();
        const auto title = usableText(object.value(QStringLiteral("title")));
        if (title.isEmpty())
            continue;
        const auto author = usableAuthors(object.value(QStringLiteral("author_name")).toArray());
        const auto duplicate = std::any_of(matches.cbegin(), matches.cend(), [&](const BookSearchHit &hit) {
            return hit.title == title && hit.author == author;
        });
        if (!duplicate)
            matches.append({title, author});
        if (matches.size() == 8)
            break;
    }
    return {matches.isEmpty() ? BookSearchStatus::InvalidResponse : BookSearchStatus::Found, matches};
}
