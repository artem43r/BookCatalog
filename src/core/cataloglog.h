/**
 * @file cataloglog.h
 * Объявляет функции журнала BookCatalog.
 * Нужен, чтобы получить путь к файлу журнала и направить туда сообщения приложения и Qt.
 */

#pragma once
#include <QString>
// Использовать каталог данных программы, а не текущую папку запуска.
QString catalogLogPath();
// Записывать сообщения Qt в журнал, а при сбое — в stderr.
void installCatalogLog();
