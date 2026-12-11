#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>

class QLineEdit;
class QComboBox;
class QSpinBox;
class QAction;
class QAbstractItemModel;
class CatalogFilter;
class QTableView;

struct Book
{
    QString title, author, genre;
    int rating = 5;
};

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void clearForm();
    void deleteSelected();
    void showSearch();
    void importText();
    void importJson();
    void exportJson();
    void importCsv();
    void exportCsv();
    void editBook(int sourceRow = -1);
    void showAbout();

private:
    void createActions();
    void createMenus();
    void createToolBar();
    void createCentralWidget();
    void showTemporaryStatus(const QString &message, int durationMs);

    QTimer m_statusTimer;

    void createModel();
    bool storeBook(const Book &book, int row);
    bool writeBooks(const QList<Book> &books, int row = -1);
    void reloadBooks();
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
