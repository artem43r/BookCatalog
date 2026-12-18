#pragma once

#include <QRegularExpression>
#include <QString>

namespace BookValidation {
inline constexpr int MIN_RATING = 1;
inline constexpr int MAX_RATING = 5;
}

// Visible fields shared by the UI and interchange formats; SQLite owns the internal row ID.
struct Book
{
    QString title, author, genre;
    int rating = BookValidation::MAX_RATING;
};

namespace BookValidation {
// Match one nonblank line without NUL; the same rule is used by form validators.
inline QRegularExpression textExpression()
{
    return QRegularExpression(QStringLiteral(R"([^\r\n\x00]*[^\s\x00][^\r\n\x00]*)"),
                              QRegularExpression::UseUnicodePropertiesOption);
}

// Validate the complete logical record before importing or writing it.
inline bool isValid(const Book &book)
{
    static const QRegularExpression full(
        QRegularExpression::anchoredPattern(textExpression().pattern()),
        QRegularExpression::UseUnicodePropertiesOption);
    return full.match(book.title).hasMatch() && full.match(book.author).hasMatch()
        && full.match(book.genre).hasMatch() && book.rating >= MIN_RATING && book.rating <= MAX_RATING;
}
}
