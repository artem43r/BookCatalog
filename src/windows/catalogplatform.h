/**
 * @file catalogplatform.h
 * Объявляет подключение системных действий каталога.
 * Нужен, чтобы главное окно использовало уведомления, журнал и пути данных на Windows и Linux.
 */

#pragma once
class QMainWindow;
class QMenu;
void setupCatalogPlatform(QMainWindow *window, QMenu *menu);
