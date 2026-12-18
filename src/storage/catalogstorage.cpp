#include "catalogstorage.h"
#include "catalogcolumns.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace CatalogStorage {
namespace {

constexpr int ONE_RECORD = 1;

// Возвращаем исходную ошибку Qt SQL, не связывая хранилище с диалогами.
Result queryError(const QSqlError &error)
{
    return {Status::DatabaseError, error.text()};
}

// При выходе из области видимости откатываем незавершённые изменения; сначала сохраняем текст ошибки.
class Transaction final
{
public:
    explicit Transaction(QSqlDatabase &db) : m_db(db), m_active(db.transaction()) {}
    Transaction(const Transaction &) = delete;
    Transaction &operator=(const Transaction &) = delete;

    // Досрочный выход откатывает пакет, если фиксация не состоялась.
    ~Transaction()
    {
        if (m_active)
            m_db.rollback();
    }

    bool isActive() const { return m_active; }

    // Если база отказала в фиксации, откат остаётся активным.
    bool commit()
    {
        if (!m_active || !m_db.commit())
            return false;
        m_active = false;
        return true;
    }

private:
    QSqlDatabase &m_db;
    bool m_active;
};

} // анонимное пространство имён

// Создаём таблицу только при её отсутствии, не меняя существующую базу.
Result ensureSchema(QSqlDatabase db)
{
    if (!db.isOpen())
        return queryError(db.lastError());
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS books (title TEXT NOT NULL, author TEXT NOT NULL, "
             "genre TEXT NOT NULL, rating INTEGER NOT NULL CHECK (rating BETWEEN %1 AND %2), "
            "id INTEGER PRIMARY KEY)").arg(BookValidation::MIN_RATING).arg(BookValidation::MAX_RATING)))
        return queryError(query.lastError());
    return {};
}

// Проверяем данные до транзакции: неверная строка не должна привести к частичному импорту.
Result writeBooks(QSqlDatabase db, const QList<Book> &books, std::optional<qint64> bookId)
{
    if (books.isEmpty() && !bookId)
        return {};
    if (bookId && books.size() != ONE_RECORD)
        return {Status::InvalidBook, {}};
    for (const Book &book : books) {
        if (!BookValidation::isValid(book))
            return {Status::InvalidBook, {}};
    }
    if (!db.isOpen())
        return queryError(db.lastError());

    Transaction transaction(db);
    if (!transaction.isActive())
        return queryError(db.lastError());

    QSqlQuery query(db);
    const bool prepared = query.prepare(bookId
        ? QStringLiteral("UPDATE books SET title=?, author=?, genre=?, rating=? WHERE id=?")
        : QStringLiteral("INSERT INTO books(title, author, genre, rating) VALUES(?, ?, ?, ?)"));
    if (!prepared)
        return queryError(query.lastError());

    for (const Book &book : books) {
        query.bindValue(CatalogColumns::TITLE, book.title);
        query.bindValue(CatalogColumns::AUTHOR, book.author);
        query.bindValue(CatalogColumns::GENRE, book.genre);
        query.bindValue(CatalogColumns::RATING, book.rating);
        if (bookId)
            query.bindValue(CatalogColumns::ID, *bookId);
        if (!query.exec())
            return queryError(query.lastError());
        if (bookId && query.numRowsAffected() != ONE_RECORD)
            return {Status::MissingBook, {}};
    }

    if (!transaction.commit())
        return queryError(db.lastError());
    return {};
}

// Удаляем по ID из базы, а не по номеру строки после сортировки или фильтрации.
Result deleteBook(QSqlDatabase db, qint64 id)
{
    if (!db.isOpen())
        return queryError(db.lastError());

    QSqlQuery query(db);
    if (!query.prepare(QStringLiteral("DELETE FROM books WHERE id = ?")))
        return queryError(query.lastError());
    query.addBindValue(id);
    if (!query.exec())
        return queryError(query.lastError());
    if (query.numRowsAffected() != ONE_RECORD)
        return {Status::MissingBook, {}};
    return {};
}

} // пространство имён CatalogStorage
