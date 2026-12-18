#pragma once
#include <QString>
// Use the application's data directory rather than the current working directory.
QString catalogLogPath();
// Route Qt messages to the catalog log, with a stderr fallback.
void installCatalogLog();
