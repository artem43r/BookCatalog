/******************************************************************************
* Общие правила проверки полей книги перед добавлением в каталог.
******************************************************************************/

#pragma once

#include <QRegularExpression>
#include <QString>

namespace BookValidation {
inline constexpr int MIN_RATING = 1;
inline constexpr int MAX_RATING = 5;
}

// Общие поля для интерфейса и обмена; внутренний ID хранится в SQLite.
struct Book
{
    QString title, author, genre;
    int rating = BookValidation::MAX_RATING;
};

namespace BookValidation {
// Ищем одну непустую строку без нулевых символов; это же правило использует форма.
inline QRegularExpression textExpression()
{
    return QRegularExpression(QStringLiteral(R"([^\r\n\x00]*[^\s\x00][^\r\n\x00]*)"),
                              QRegularExpression::UseUnicodePropertiesOption);
}

// Проверяем всю запись перед импортом или сохранением.
inline bool isValid(const Book &book)
{
    static const QRegularExpression full(
        QRegularExpression::anchoredPattern(textExpression().pattern()),
        QRegularExpression::UseUnicodePropertiesOption);
    return full.match(book.title).hasMatch() && full.match(book.author).hasMatch()
        && full.match(book.genre).hasMatch() && book.rating >= MIN_RATING && book.rating <= MAX_RATING;
}
}
