#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>

class QLineEdit;
class QComboBox;
class QSpinBox;
class QAction;
class QAbstractItemModel;
class QSortFilterProxyModel;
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

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void clearForm();
    void deleteSelected();
    void showSearch();
    void importText();
    void importJson();
    void exportJson();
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
    void storeBook(const Book &book, int row);
    bool appendBooks(const QList<Book> &books);
    Book bookAt(int row) const;
    QAbstractItemModel *m_books = nullptr;
    QSortFilterProxyModel *m_proxy = nullptr;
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
