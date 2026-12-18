#pragma once

#include "catalog.h"
#include "pricing.h"
#include <QMainWindow>

class QLabel;
class QLineEdit;
class QTableWidget;
class QFormLayout;

class MainWindow : public QMainWindow
{
public:
    MainWindow();

private:
    void fileDialog(bool create, bool budget = false);
    void openBudget(const QString& path);
    void openCatalog(const QString& path);
    void refresh();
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
    BookRecord requireBook(int code) const;
    QString newPath(const QString& title, const QString& filter,
                    const QString& extension);
    QString checkedPath(const QString& path, bool creating) const;

    const QString workspace;
    std::string catalog;
    QTableWidget* table;
    QLabel* currentFile;
    QLineEdit* filter;
    QWidget* tools;
    QMenu* catalogMenu;
    PrintRates rates;
};

