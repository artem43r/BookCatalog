#pragma once

class QDialog;
class QFormLayout;
class QLineEdit;
class QNetworkAccessManager;

void addBookLookupFields(QDialog *dialog, QFormLayout *layout,
                         QLineEdit *title, QLineEdit *author, bool focusIsbn,
                         QNetworkAccessManager *networkOverride = nullptr);
