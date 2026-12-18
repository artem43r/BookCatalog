/******************************************************************************
* Объявление главного окна и команд каталога, доступных пользователю.
******************************************************************************/

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include <optional>
#include "bookvalidation.h"

class QByteArray;
class QLineEdit;
class QComboBox;
class QSpinBox;
class QAction;
class QAbstractItemModel;
class CatalogFilter;
class QTableView;
namespace CatalogStorage { struct Result; }

// Владеет окном каталога, диалогами и действиями интерфейса.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr, const QString &databasePath = {});
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    static constexpr int NEW_BOOK_ROW = -1;

private slots:
    void clearForm();
    void deleteSelected();
    void showSearch();
    void importText();
    void importJson();
    void exportJson();
    void importCsv();
    void exportCsv();
    void editBook(int sourceRow = NEW_BOOK_ROW, bool focusIsbn = false);
    void showAbout();

private:
    void createActions();
    void createMenus();
    void createToolBar();
    void createCentralWidget();
    void showTemporaryStatus(const QString &message, int durationMs);

    QTimer m_statusTimer;

    void createModel(const QString &databasePath);
    bool storeBook(const Book &book, std::optional<qint64> bookId);
    bool writeBooks(const QList<Book> &books, std::optional<qint64> bookId = std::nullopt);
    void reloadBooks();
    bool checkStorageResult(const CatalogStorage::Result &result, const QString &title,
                            const char *logContext);
    void finishFileImport(const QList<Book> &books);
    void finishFileExport(const QString &path, const QByteArray &contents, const QString &message);
    QList<Book> catalogSnapshot() const;
    void applyTheme(bool dark);
    bool m_dark = false;
    bool appendBooks(const QList<Book> &books);
    Book bookAt(int row) const;
    QAbstractItemModel *m_books = nullptr;
    CatalogFilter *m_proxy = nullptr;
    QComboBox *m_filterGenre = nullptr;
    QTableView *m_table = nullptr;
    QLineEdit *m_search = nullptr;
    QAction *m_deleteAction = nullptr;

    QAction *m_newAction = nullptr;
    QAction *m_clearAction = nullptr;
    QAction *m_searchAction = nullptr;
    QAction *m_exitAction = nullptr;
    QAction *m_aboutAction = nullptr;
};

#endif // MAINWINDOW_H
