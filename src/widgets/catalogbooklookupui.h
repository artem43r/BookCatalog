#pragma once

class QDialog;
class QFormLayout;
class QLineEdit;
class QNetworkAccessManager;

// Add optional Open Library autofill; the owner still controls saving the catalog entry.
void addBookLookupFields(QDialog *dialog, QFormLayout *layout,
                         QLineEdit *title, QLineEdit *author, bool focusIsbn,
                         QNetworkAccessManager *networkOverride = nullptr);
