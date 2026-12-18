#include "catalogbooklookup.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QUrlQuery>
#include <algorithm>
#include <optional>

namespace {
constexpr int ISBN_10_LENGTH = 10;
constexpr int ISBN_13_LENGTH = 13;
constexpr int ISBN_10_MODULUS = 11;
constexpr int ISBN_13_MODULUS = 10;
constexpr int ISBN_13_ODD_WEIGHT = 1;
constexpr int ISBN_13_EVEN_WEIGHT = 3;
constexpr int ISBN_13_WEIGHT_PERIOD = 2;
constexpr auto BOOKLAND_PREFIX_FIRST = "978";
constexpr auto BOOKLAND_PREFIX_SECOND = "979";
constexpr int MAX_SEARCH_RESULTS = 8;
constexpr int ISBN_RESULT_LIMIT = 3;

// Use the same endpoint and common query options for both lookup modes.
QUrl searchUrl(QUrlQuery query, const QString &fields, int limit)
{
    QUrl url(QStringLiteral("https://openlibrary.org/search.json"));
    query.addQueryItem(QStringLiteral("fields"), fields);
    query.addQueryItem(QStringLiteral("limit"), QString::number(limit));
    url.setQuery(query);
    return url;
}

// Both lookup modes consume the same Open Library response envelope.
std::optional<QJsonArray> searchDocuments(const QByteArray &json)
{
    const auto docs = QJsonDocument::fromJson(json).object().value(QStringLiteral("docs"));
    if (!docs.isArray())
        return std::nullopt;
    return docs.toArray();
}

// Collapse display whitespace and reject embedded NULs before showing API text.
QString usableText(const QJsonValue &value)
{
    const QString text = value.toString().simplified();
    return text.contains(QChar(u'\0')) ? QString() : text;
}

// Preserve author order while removing empty and repeated names.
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

// Read the two common display fields from an Open Library result.
BookSearchHit bookHit(const QJsonObject &object)
{
    return {usableText(object.value(QStringLiteral("title"))),
            usableAuthors(object.value(QStringLiteral("author_name")).toArray())};
}
}

// Remove ISBN display separators, then apply the checksum of the matching ISBN format.
QString normalizeBookIsbn(const QString &input)
{
    QString isbn;
    for (QChar ch : input) {
        if (ch.isSpace() || ch == QLatin1Char('-'))
            continue;
        isbn += ch == QLatin1Char('x') ? QLatin1Char('X') : ch;
        if (isbn.size() > ISBN_13_LENGTH)
            return {};
    }

    const bool isbn10 = isbn.size() == ISBN_10_LENGTH;
    if (!isbn10 && (isbn.size() != ISBN_13_LENGTH
        || (!isbn.startsWith(QLatin1StringView(BOOKLAND_PREFIX_FIRST))
            && !isbn.startsWith(QLatin1StringView(BOOKLAND_PREFIX_SECOND)))))
        return {};

    int sum = 0;
    for (qsizetype i = 0; i < isbn.size(); ++i) {
        const auto ch = isbn.at(i).unicode();
        int digit;
        if (isbn10 && i == ISBN_10_LENGTH - 1 && ch == 'X')
            digit = ISBN_10_MODULUS - 1;
        else if (ch >= '0' && ch <= '9')
            digit = ch - '0';
        else
            return {};
        // ISBN-10 uses descending weights; ISBN-13 alternates 1 and 3.
        const int weight = isbn10 ? ISBN_10_LENGTH - int(i)
                                  : (i % ISBN_13_WEIGHT_PERIOD == 0 ? ISBN_13_ODD_WEIGHT : ISBN_13_EVEN_WEIGHT);
        sum += digit * weight;
    }
    return sum % (isbn10 ? ISBN_10_MODULUS : ISBN_13_MODULUS) == 0 ? isbn : QString();
}

// ISBN lookup accepts only an exact edition, even if the API returned broader matches.
BookLookupResult parseBookLookupResponse(const QByteArray &json, const QString &isbn)
{
    const auto docs = searchDocuments(json);
    if (!docs || isbn.isEmpty())
        return {};

    bool matched = false;
    for (const auto doc : *docs) {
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

        const auto hit = bookHit(object);
        if (!hit.title.isEmpty() || !hit.author.isEmpty())
            return {BookLookupStatus::Found, hit.title, hit.author};
    }
    return {matched ? BookLookupStatus::InvalidResponse : BookLookupStatus::NotFound, {}, {}};
}

// Encode title and author separately so neither field can change the query structure.
QUrl makeBookSearchUrl(const QString &title, const QString &author)
{
    const QString name = title.simplified();
    const QString writer = author.simplified();
    if (name.isEmpty() && writer.isEmpty())
        return {};

    QUrlQuery query;
    if (!name.isEmpty())
        query.addQueryItem(QStringLiteral("title"), QString::fromLatin1(QUrl::toPercentEncoding(name)));
    if (!writer.isEmpty())
        query.addQueryItem(QStringLiteral("author"), QString::fromLatin1(QUrl::toPercentEncoding(writer)));
    return searchUrl(query, QStringLiteral("title,author_name"), MAX_SEARCH_RESULTS);
}

// Request edition identifiers so the response parser can require an exact ISBN.
QUrl makeIsbnSearchUrl(const QString &isbn)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("q"), QStringLiteral("isbn:") + isbn);
    return searchUrl(query, QStringLiteral("title,author_name,isbn"), ISBN_RESULT_LIMIT);
}

// Keep API relevance order and skip duplicates without consuming the display limit.
BookSearchResult parseBookSearchResponse(const QByteArray &json)
{
    const auto docs = searchDocuments(json);
    if (!docs)
        return {};
    if (docs->isEmpty())
        return {BookSearchStatus::NotFound, {}};

    QList<BookSearchHit> matches;
    for (const auto doc : *docs) {
        const auto candidate = bookHit(doc.toObject());
        if (candidate.title.isEmpty())
            continue;
        const auto duplicate = std::any_of(matches.cbegin(), matches.cend(), [&](const BookSearchHit &hit) {
            return hit.title == candidate.title && hit.author == candidate.author;
        });
        if (!duplicate)
            matches.append(candidate);
        if (matches.size() == MAX_SEARCH_RESULTS)
            break;
    }
    return {matches.isEmpty() ? BookSearchStatus::InvalidResponse : BookSearchStatus::Found, matches};
}
