#include "catalogbooklookup.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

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

        const auto usableText = [](const QJsonValue &value) {
            const QString text = value.toString().simplified();
            return text.contains(QChar(u'\0')) ? QString() : text;
        };
        const QString title = usableText(object.value(QStringLiteral("title")));
        QStringList authors;
        for (const auto item : object.value(QStringLiteral("author_name")).toArray()) {
            const auto author = usableText(item);
            if (!author.isEmpty() && !authors.contains(author))
                authors.append(author);
        }
        if (!title.isEmpty() || !authors.isEmpty())
            return {BookLookupStatus::Found, title, authors.join(QStringLiteral(", "))};
    }
    return {matched ? BookLookupStatus::InvalidResponse : BookLookupStatus::NotFound, {}, {}};
}
