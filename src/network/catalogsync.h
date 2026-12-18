#pragma once
#include <QString>
#include <functional>
#include <QList>

struct Book;
class QWidget;
void syncCatalog(QWidget *parent, const QList<Book> &books,
                 const std::function<bool(const QList<Book>&)> &apply);
