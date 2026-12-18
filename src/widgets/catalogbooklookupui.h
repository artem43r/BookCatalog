/**
 * @file catalogbooklookupui.h
 * Объявляет элементы поиска Open Library для формы книги.
 * Нужен для подстановки найденных названия и автора без автоматического сохранения записи.
 */

#pragma once

class QDialog;
class QFormLayout;
class QLineEdit;
class QNetworkAccessManager;

// Добавить автозаполнение из Open Library, не сохраняя запись без пользователя.
void addBookLookupFields(QDialog *dialog, QFormLayout *layout,
                         QLineEdit *title, QLineEdit *author, bool focusIsbn,
                         QNetworkAccessManager *networkOverride = nullptr);
