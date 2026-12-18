#pragma once

#include <functional>
#include <QList>

struct Book;
class QWidget;
// Run a UDP snapshot exchange on the local network; apply a validated batch once per revision.
void syncCatalog(QWidget *parent, const QList<Book> &books,
                 const std::function<bool(const QList<Book>&)> &apply);
