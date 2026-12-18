#include "catalogjson.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace CatalogJson {
namespace {

constexpr int FORMAT_VERSION = 1;
constexpr int INVALID_INTEGER = -1;
constexpr qsizetype NO_FAILED_ROW = 0;
// Общие имена полей исключают расхождение между чтением и записью.
constexpr QLatin1StringView VERSION_KEY("version");
constexpr QLatin1StringView BOOKS_KEY("books");
constexpr QLatin1StringView TITLE_KEY("title");
constexpr QLatin1StringView AUTHOR_KEY("author");
constexpr QLatin1StringView GENRE_KEY("genre");
constexpr QLatin1StringView RATING_KEY("rating");

} // анонимное пространство имён

// Записываем видимые поля в формат обмена с номером версии, без ID из базы.
QByteArray encode(const QList<Book> &books)
{
    QJsonArray rows;
    for (const Book &book : books) {
        rows.append(QJsonObject{
            {QString(TITLE_KEY), book.title},
            {QString(AUTHOR_KEY), book.author},
            {QString(GENRE_KEY), book.genre},
            {QString(RATING_KEY), book.rating}
        });
    }
    return QJsonDocument(QJsonObject{
        {QString(VERSION_KEY), FORMAT_VERSION},
        {QString(BOOKS_KEY), rows}
    }).toJson();
}

// Проверяем весь файл, прежде чем передать записи на вставку.
DecodeResult decode(const QByteArray &contents)
{
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(contents, &error);
    const auto object = document.object();
    const auto rows = object.value(BOOKS_KEY);
    if (error.error != QJsonParseError::NoError || !document.isObject()
        || object.value(VERSION_KEY).toInt(INVALID_INTEGER) != FORMAT_VERSION
        || !rows.isArray()) {
        return {Status::InvalidDocument, {}, NO_FAILED_ROW};
    }

    const auto array = rows.toArray();
    QList<Book> books;
    books.reserve(array.size());
    for (qsizetype i = 0; i < array.size(); ++i) {
        const auto row = array.at(i);
        const auto item = row.toObject();
        const auto title = item.value(TITLE_KEY);
        const auto author = item.value(AUTHOR_KEY);
        const auto genre = item.value(GENRE_KEY);
        const auto rating = item.value(RATING_KEY);
        const Book book{title.toString(), author.toString(), genre.toString(), rating.toInt(INVALID_INTEGER)};
        if (!row.isObject() || !title.isString() || !author.isString() || !genre.isString()
            || !rating.isDouble() || !BookValidation::isValid(book)) {
            return {Status::InvalidBook, {}, i + 1};
        }
        books.append(book);
    }
    return {Status::Ok, books, NO_FAILED_ROW};
}

} // пространство имён CatalogJson
