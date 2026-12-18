/**
 * @file catalogsync.h
 * Объявляет диалог обмена снимками каталога по UDP.
 * Нужен, чтобы передавать книги между экземплярами приложения и отдавать проверенные записи на сохранение.
 */

#pragma once

#include <functional>
#include <QList>

struct Book;
class QWidget;
// Обменяться снимком по UDP в локальной сети и применить проверенный пакет один раз для каждой версии.
void syncCatalog(QWidget *parent, const QList<Book> &books,
                 const std::function<bool(const QList<Book>&)> &apply);
