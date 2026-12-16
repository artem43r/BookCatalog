#pragma once

#include <QRegularExpression>
#include <QString>

struct Book
{
    QString title, author, genre;
    int rating = 5;
};

namespace BookValidation {
inline QRegularExpression textExpression()
{
    return QRegularExpression(QStringLiteral(R"([^\r\n\x00]*[^\s\x00][^\r\n\x00]*)"),
                              QRegularExpression::UseUnicodePropertiesOption);
}

inline bool isValid(const Book &book)
{
    static const QRegularExpression full(
        QRegularExpression::anchoredPattern(textExpression().pattern()),
        QRegularExpression::UseUnicodePropertiesOption);
    return full.match(book.title).hasMatch() && full.match(book.author).hasMatch()
        && full.match(book.genre).hasMatch() && book.rating >= 1 && book.rating <= 5;
}
}
