#include "catalogjson.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace CatalogJson {
namespace {

constexpr int FORMAT_VERSION = 1;

} // namespace

QByteArray encode(const QList<Book> &books)
{
    QJsonArray rows;
    for (const Book &book : books) {
        rows.append(QJsonObject{
            {QStringLiteral("title"), book.title},
            {QStringLiteral("author"), book.author},
            {QStringLiteral("genre"), book.genre},
            {QStringLiteral("rating"), book.rating}
        });
    }
    return QJsonDocument(QJsonObject{
        {QStringLiteral("version"), FORMAT_VERSION},
        {QStringLiteral("books"), rows}
    }).toJson();
}

DecodeResult decode(const QByteArray &contents)
{
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(contents, &error);
    const auto object = document.object();
    const auto rows = object.value(QStringLiteral("books"));
    if (error.error != QJsonParseError::NoError || !document.isObject()
        || object.value(QStringLiteral("version")).toInt(-1) != FORMAT_VERSION
        || !rows.isArray()) {
        return {Status::InvalidDocument, {}, 0};
    }

    const auto array = rows.toArray();
    QList<Book> books;
    books.reserve(array.size());
    for (qsizetype i = 0; i < array.size(); ++i) {
        const auto row = array.at(i);
        const auto item = row.toObject();
        const auto title = item.value(QStringLiteral("title"));
        const auto author = item.value(QStringLiteral("author"));
        const auto genre = item.value(QStringLiteral("genre"));
        const auto rating = item.value(QStringLiteral("rating"));
        const Book book{title.toString(), author.toString(), genre.toString(), rating.toInt(-1)};
        if (!row.isObject() || !title.isString() || !author.isString() || !genre.isString()
            || !rating.isDouble() || !BookValidation::isValid(book)) {
            return {Status::InvalidBook, {}, i + 1};
        }
        books.append(book);
    }
    return {Status::Ok, books, 0};
}

} // namespace CatalogJson
