#pragma once

#include "catalog.h"
#include "postgres_catalog.h"
#include "pricing.h"
#include <QMainWindow>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QFormLayout;

class MainWindow : public QMainWindow
{
public:
    MainWindow();

private:
    void fileDialog(bool create, bool budget = false);
    void createDatabaseCatalog();
    void openDatabaseCatalog();
    void importDatabaseCatalog();
    void selectDatabaseCatalog(int id, const QString& name);
    QString askCatalogName(const QString& title, const QString& initial = {});
    void openBudget(const QString& path);
    void openCatalog(const QString& path);
    void refresh();
    void visitCurrentCatalog(const BookVisitor& visit);
    void showBook(const BookRecord& book);
    void addBook();
    void editBook();
    void deleteBook();
    void findBook();
    void calculate();
    void saveBudget();
    void backup();
    void updateActions();

    int askCode(const QString& title) const;
    BookRecord requireBook(int code);
    QString newPath(const QString& title, const QString& filter,
                    const QString& extension);
    QString checkedPath(const QString& path, bool creating) const;

    const QString workspace;
    std::string catalog;
    PostgresCatalog database;
    int databaseCatalog = 0;
    int pageOffset = 0;
    int sortColumn = 0;
    Qt::SortOrder sortOrder = Qt::AscendingOrder;
    QTableWidget* table;
    QLabel* currentFile;
    QLineEdit* filter;
    QWidget* tools;
    QWidget* pager;
    QPushButton* previousPage;
    QPushButton* nextPage;
    QMenu* catalogMenu;
    PrintRates rates;
};

