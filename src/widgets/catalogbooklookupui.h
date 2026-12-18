/******************************************************************************
* Элементы формы для поиска книг и подстановки данных Open Library.
******************************************************************************/

#pragma once

class QDialog;
class QFormLayout;
class QLineEdit;
class QNetworkAccessManager;

// Добавить автозаполнение из Open Library, не сохраняя запись без пользователя.
void addBookLookupFields(QDialog *dialog, QFormLayout *layout,
                         QLineEdit *title, QLineEdit *author, bool focusIsbn,
                         QNetworkAccessManager *networkOverride = nullptr);
