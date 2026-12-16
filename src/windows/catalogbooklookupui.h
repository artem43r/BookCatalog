#pragma once

class QDialog;
class QFormLayout;
class QLineEdit;

void addBookLookupFields(QDialog *dialog, QFormLayout *layout,
                         QLineEdit *title, QLineEdit *author, bool focusIsbn);
