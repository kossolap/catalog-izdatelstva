#include "mainwindow.h"
#include "budget.h"
#include <QCollator>

#include <QAction>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace
{
    constexpr auto maxInt = std::numeric_limits<int>::max();
    constexpr int pageSize = 100;
    constexpr auto fileFilter = "Бинарный каталог (*.bin);;Все файлы (*)";
    constexpr auto csvFilter = "Таблица CSV (*.csv)";

    class AlphabeticItem : public QTableWidgetItem
    {
        bool operator<(const QTableWidgetItem& other) const override
        {
            static const auto collator = [] {
                QCollator result(QLocale(QLocale::Russian, QLocale::Russia));
                result.setCaseSensitivity(Qt::CaseInsensitive);
                return result;
            }();
            return collator.compare(text(), other.text()) < 0;
        }
    };

    void addButtons(QDialog& dialog, QFormLayout& form)
    {
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        buttons->button(QDialogButtonBox::Ok)->setText("ОК");
        buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        form.addRow(buttons);
    }

    std::optional<BookRecord> editRecord(QWidget* parent, const QString& heading, BookRecord initial)
    {
        QDialog dialog(parent);
        dialog.setWindowTitle(heading);
        QFormLayout form(&dialog);
        auto number = [&](const QString& name, int min, int value) {
            auto* field = new QSpinBox;
            field->setRange(min, maxInt);
            field->setValue(value);
            form.addRow(name, field);
            return field;
        };
        auto* code = number("Код", 1, initial.code);
        auto* title = new QLineEdit(QString::fromStdString(initial.title));
        auto* author = new QLineEdit(QString::fromStdString(initial.author));
        form.addRow("Название", title);
        form.addRow("Автор", author);
        auto* mono = number("Чёрно-белых страниц", 0, initial.blackAndWhitePages);
        auto* color = number("Цветных страниц", 0, initial.colorPages);
        auto* run = number("Тираж", 1, initial.printRun);
        addButtons(dialog, form);
        while (dialog.exec() == QDialog::Accepted)
        {
            auto name = title->text().trimmed().toStdString();
            auto writer = author->text().trimmed().toStdString();
            if (!name.empty() && name.size() <= 4096 && !writer.empty() &&
                writer.size() <= 4096 && (mono->value() || color->value()))
                return BookRecord{code->value(), name, writer, mono->value(), color->value(), run->value()};
            QMessageBox::warning(&dialog, heading, "Укажите название, автора и хотя бы одну страницу. "
                                                  "Название и автор могут занимать до 4096 байт каждый.");
        }
        return std::nullopt;
    }

    QString rubles(std::int64_t cents)
    {
        QLocale locale(QLocale::Russian, QLocale::Russia);
        auto result = locale.toString(qlonglong(cents / 100));
        if (cents % 100)
            result += QString(",%1").arg(cents % 100, 2, 10, QLatin1Char('0'));
        return result + " ₽";
    }

    bool askRates(QWidget* parent, const QString& title, PrintRates& rates,
                  std::int64_t* budget = nullptr)
    {
        QDialog dialog(parent);
        dialog.setWindowTitle(title);
        QFormLayout form(&dialog);
        auto amount = [&](const QString& label, double maximum, double value) {
            auto* field = new QDoubleSpinBox;
            field->setLocale(QLocale(QLocale::Russian, QLocale::Russia));
            field->setDecimals(2);
            field->setRange(0, maximum);
            field->setValue(value);
            field->setSuffix(" ₽");
            form.addRow(label, field);
            return field;
        };
        auto* mono = amount("Тариф за чёрно-белую страницу", maxInt / 100.0, rates.blackAndWhite / 100.0);
        auto* color = amount("Тариф за цветную страницу", maxInt / 100.0, rates.color / 100.0);
        auto* limit = budget ? amount("Бюджет на один тираж", 1e12, 0) : nullptr;
        addButtons(dialog, form);
        if (dialog.exec() != QDialog::Accepted)
            return false;
        rates = {int(std::llround(mono->value() * 100)), int(std::llround(color->value() * 100))};
        if (limit)
            *budget = std::llround(limit->value() * 100);
        return true;
    }
}

MainWindow::MainWindow()
    : workspace(QDir::current().canonicalPath())
{
    setWindowTitle("Каталог издательства");
    resize(940, 570);
    auto* central = new QWidget;
    auto* layout = new QVBoxLayout(central);
    setCentralWidget(central);
    currentFile = new QLabel;
    currentFile->setTextFormat(Qt::PlainText);
    currentFile->setText("Каталог не открыт.");
    currentFile->setToolTip(("Рабочая папка: " + workspace).toHtmlEscaped());
    currentFile->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(currentFile);

    auto* files = menuBar()->addMenu("Файл");
    catalogMenu = menuBar()->addMenu("Каталог");
    tools = new QWidget;
    auto* grid = new QGridLayout(tools);
    grid->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(tools);
    auto run = [this](const std::function<void()>& operation) {
        try
        {
            operation();
        }
        catch (const std::exception& error)
        {
            QMessageBox::critical(this, "Ошибка", QString::fromUtf8(error.what()));
        }
    };
    auto fileAction = [&](QMenu* menu, const QString& label, std::function<void()> operation) {
        connect(menu->addAction(label), &QAction::triggered, this, [run, operation] { run(operation); });
    };
    fileAction(files, "Создать каталог в PostgreSQL…", [this] { createDatabaseCatalog(); });
    fileAction(files, "Открыть каталог из PostgreSQL…", [this] { openDatabaseCatalog(); });
    fileAction(files, "Импортировать каталог в PostgreSQL…", [this] { importDatabaseCatalog(); });
    auto* binaryFiles = files->addMenu("Бинарные каталоги");
    fileAction(binaryFiles, "Создать каталог…", [this] { fileDialog(true); });
    fileAction(binaryFiles, "Открыть каталог…", [this] { fileDialog(false); });
    fileAction(files, "Открыть список по бюджету…", [this] { fileDialog(false, true); });
    fileAction(files, "Выход", [this] { close(); });

    int position = 0;
    auto action = [&](const QString& label, std::function<void()> operation) {
        auto* button = new QPushButton(label);
        grid->addWidget(button, position / 4, position % 4);
        ++position;
        connect(button, &QPushButton::clicked, this, [run, operation] { run(operation); });
        connect(catalogMenu->addAction(label), &QAction::triggered, this, [run, operation] { run(operation); });
    };
    action("Добавить…", [this] { addBook(); });
    action("Изменить…", [this] { editBook(); });
    action("Удалить…", [this] { deleteBook(); });
    action("Найти по коду…", [this] { findBook(); });
    action("Рассчитать цену…", [this] { calculate(); });
    action("Сохранить список по бюджету…", [this] { saveBudget(); });
    action("Сделать резервную копию…", [this] { backup(); });
    action("Показать весь каталог", [this] {
        const QSignalBlocker block(filter);
        filter->clear();
        pageOffset = 0;
        refresh();
    });

    filter = new QLineEdit;
    filter->setPlaceholderText("Фильтр по названию или автору");
    layout->addWidget(filter);
    connect(filter, &QLineEdit::textChanged, this, [run, this] {
        pageOffset = 0;
        run([this] { refresh(); });
    });
    table = new QTableWidget(0, 6);
    table->setHorizontalHeaderLabels({"Код", "Название", "Автор", "Ч/б страниц", "Цветных страниц", "Тираж"});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table->horizontalHeader()->setSortIndicator(0, Qt::AscendingOrder);
    table->setSortingEnabled(true);
    connect(table->horizontalHeader(), &QHeaderView::sectionClicked, this, [run, this](int column) {
        if (!databaseCatalog)
            return;
        sortOrder = column == sortColumn && sortOrder == Qt::AscendingOrder
            ? Qt::DescendingOrder : Qt::AscendingOrder;
        sortColumn = column;
        pageOffset = 0;
        run([this] { refresh(); });
    });
    layout->addWidget(table);

    pager = new QWidget;
    auto* navigation = new QHBoxLayout(pager);
    navigation->setContentsMargins(0, 0, 0, 0);
    previousPage = new QPushButton("Предыдущая страница");
    nextPage = new QPushButton("Следующая страница");
    navigation->addWidget(previousPage);
    navigation->addWidget(nextPage);
    navigation->addStretch();
    connect(previousPage, &QPushButton::clicked, this, [run, this] {
        pageOffset -= pageSize;
        run([this] { refresh(); });
    });
    connect(nextPage, &QPushButton::clicked, this, [run, this] {
        pageOffset += pageSize;
        run([this] { refresh(); });
    });
    layout->addWidget(pager);
    pager->hide();
    updateActions();
}

void MainWindow::updateActions()
{
    const bool active = databaseCatalog || !catalog.empty();
    tools->setEnabled(active);
    filter->setEnabled(active);
    catalogMenu->setEnabled(active);
}

QString MainWindow::checkedPath(const QString& path, bool creating) const
{
    const QFileInfo info(path);
    QString resolved;
    if (creating)
    {
        const auto parent = info.dir().canonicalPath();
        if (!parent.isEmpty() && !info.fileName().isEmpty())
            resolved = QDir(parent).filePath(info.fileName());
    }
    else if (info.isFile())
    {
        resolved = info.canonicalFilePath();
    }

    if (resolved.isEmpty())
        throw std::runtime_error("Выберите файл в существующей папке.");
    const auto relative = QDir(workspace).relativeFilePath(resolved);
    if (!QDir::isRelativePath(relative) || relative == ".." ||
        relative.startsWith("../") || relative == ".")
        throw std::runtime_error("Выберите файл внутри рабочей папки программы.");
    return resolved;
}

QString MainWindow::newPath(const QString& title, const QString& filter,
                            const QString& extension)
{
    QFileDialog dialog(this, title, workspace, filter);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix(extension);
    dialog.setOption(QFileDialog::DontConfirmOverwrite);
    if (dialog.exec() != QDialog::Accepted)
        return {};
    return checkedPath(dialog.selectedFiles().first(), true);
}

void MainWindow::fileDialog(bool create, bool budget)
{
    const auto chosen = create ? newPath("Создать каталог", fileFilter, "bin") :
        QFileDialog::getOpenFileName(this,
            budget ? "Открыть список по бюджету" : "Открыть каталог", workspace, fileFilter);
    if (chosen.isEmpty())
        return;
    if (budget)
    {
        openBudget(checkedPath(chosen, false));
        return;
    }
    if (create)
        createCatalog(chosen.toStdString());
    openCatalog(chosen);
}

void MainWindow::openCatalog(const QString& path)
{
    const auto resolved = checkedPath(path, false);
    checkCatalog(resolved.toStdString());
    catalog = resolved.toStdString();
    databaseCatalog = 0;
    currentFile->setText("Открыт файл: " + resolved);
    const QSignalBlocker block(filter);
    filter->clear();
    updateActions();
    refresh();
}

QString MainWindow::askCatalogName(const QString& title, const QString& initial)
{
    bool ok = false;
    const auto name = QInputDialog::getText(this, title, "Название каталога",
                                            QLineEdit::Normal, initial, &ok).trimmed();
    if (ok && name.isEmpty())
        throw std::runtime_error("Введите название каталога.");
    return ok ? name : QString();
}

void MainWindow::selectDatabaseCatalog(int id, const QString& name)
{
    databaseCatalog = id;
    catalog.clear();
    pageOffset = 0;
    sortColumn = 0;
    sortOrder = Qt::AscendingOrder;
    currentFile->setText("Каталог PostgreSQL: " + name);
    const QSignalBlocker block(filter);
    filter->clear();
    updateActions();
    refresh();
}

void MainWindow::createDatabaseCatalog()
{
    const auto name = askCatalogName("Создать каталог в PostgreSQL");
    if (!name.isEmpty())
        selectDatabaseCatalog(database.create(name), name);
}

void MainWindow::openDatabaseCatalog()
{
    const auto names = database.names();
    if (names.isEmpty())
    {
        QMessageBox::information(this, "Открыть каталог", "В PostgreSQL пока нет каталогов.");
        return;
    }
    bool ok = false;
    const auto name = QInputDialog::getItem(this, "Открыть каталог из PostgreSQL",
                                            "Каталог", names, 0, false, &ok);
    if (ok)
        selectDatabaseCatalog(database.open(name), name);
}

void MainWindow::importDatabaseCatalog()
{
    const auto chosen = QFileDialog::getOpenFileName(this, "Импортировать бинарный каталог",
                                                     workspace, fileFilter);
    if (chosen.isEmpty())
        return;
    const auto path = checkedPath(chosen, false);
    const auto name = askCatalogName("Импортировать каталог в PostgreSQL",
                                     QFileInfo(path).completeBaseName());
    if (!name.isEmpty())
        selectDatabaseCatalog(database.importFile(name, path.toStdString()), name);
}

void MainWindow::showBook(const BookRecord& book)
{
    const int row = table->rowCount();
    table->insertRow(row);
    const QVariant values[] = {book.code, QString::fromStdString(book.title),
                               QString::fromStdString(book.author), book.blackAndWhitePages,
                               book.colorPages, book.printRun};
    for (int column = 0; column < table->columnCount(); ++column)
    {
        auto* item = column == 1 || column == 2 ? new AlphabeticItem : new QTableWidgetItem;
        item->setData(Qt::DisplayRole, values[column]);
        if (column == 1 || column == 2)
            item->setToolTip(values[column].toString().toHtmlEscaped());
        table->setItem(row, column, item);
    }
}

void MainWindow::refresh()
{
    if (!databaseCatalog && catalog.empty())
        return;
    table->setSortingEnabled(false);
    table->setRowCount(0);
    const auto query = filter->text().trimmed();
    bool hasNext = false;
    try
    {
        if (databaseCatalog)
        {
            const auto renderPage = [&] {
                return database.visitPage(databaseCatalog, query, sortColumn, sortOrder, pageOffset,
                                          pageSize, [this](const BookRecord& book) { showBook(book); });
            };
            hasNext = renderPage();
            if (pageOffset && table->rowCount() == 0)
            {
                pageOffset = 0;
                hasNext = renderPage();
            }
        }
        else
        {
            visitCatalog(catalog, [&](const BookRecord& book) {
                if (query.isEmpty() || QString::fromStdString(book.title).contains(query, Qt::CaseInsensitive) ||
                    QString::fromStdString(book.author).contains(query, Qt::CaseInsensitive))
                    showBook(book);
            });
        }
    }
    catch (...)
    {
        table->setSortingEnabled(!databaseCatalog);
        pager->hide();
        throw;
    }
    table->setSortingEnabled(!databaseCatalog);
    if (databaseCatalog)
    {
        auto* header = table->horizontalHeader();
        header->setSortIndicator(sortColumn, sortOrder);
        header->setSortIndicatorShown(true);
    }
    pager->setVisible(databaseCatalog && (pageOffset || hasNext));
    previousPage->setEnabled(pageOffset > 0);
    nextPage->setEnabled(hasNext);
    if (table->rowCount() == 0)
        statusBar()->showMessage(query.isEmpty() ?
            "Каталог пуст. Нажмите «Добавить…», чтобы внести первое издание." :
            "Издания по этому фильтру не найдены.");
    else if (databaseCatalog && (pageOffset || hasNext))
        statusBar()->showMessage(QString("Показаны издания с %1 по %2")
                                 .arg(pageOffset + 1).arg(pageOffset + table->rowCount()));
    else
        statusBar()->showMessage(QString("Показано изданий: %1").arg(table->rowCount()));
}

void MainWindow::visitCurrentCatalog(const BookVisitor& visit)
{
    if (databaseCatalog)
        database.visit(databaseCatalog, visit);
    else
        visitCatalog(catalog, visit);
}

int MainWindow::askCode(const QString& title) const
{
    const auto* item = table->item(table->currentRow(), 0);
    bool ok = false;
    const int code = QInputDialog::getInt(const_cast<MainWindow*>(this), title, "Код издания",
                                          item ? item->data(Qt::DisplayRole).toInt() : 1,
                                          1, maxInt, 1, &ok);
    return ok ? code : 0;
}

BookRecord MainWindow::requireBook(int code)
{
    const auto book = databaseCatalog ? database.find(databaseCatalog, code)
                                      : findCatalogRecord(catalog, code);
    if (!book)
        throw std::runtime_error("Издание с таким кодом не найдено.");
    return *book;
}

void MainWindow::addBook()
{
    const auto book = editRecord(this, "Добавить издание", {1, {}, {}, 1, 0, 1});
    if (book)
    {
        if (databaseCatalog)
            database.add(databaseCatalog, *book);
        else
            addCatalogRecord(catalog, *book);
        refresh();
    }
}

void MainWindow::editBook()
{
    const int code = askCode("Изменить издание");
    if (!code)
        return;
    const auto book = editRecord(this, "Изменить издание", requireBook(code));
    if (book)
    {
        if (databaseCatalog)
            database.update(databaseCatalog, code, *book);
        else
            updateCatalogRecord(catalog, code, *book);
        refresh();
    }
}

void MainWindow::deleteBook()
{
    const int code = askCode("Удалить издание");
    if (!code)
        return;
    const auto book = requireBook(code);
    QMessageBox confirm(QMessageBox::Question, "Удалить издание",
                        QString("Удалить издание «%1»?").arg(QString::fromStdString(book.title)),
                        QMessageBox::Yes | QMessageBox::No, this);
    confirm.setTextFormat(Qt::PlainText);
    confirm.button(QMessageBox::Yes)->setText("Удалить");
    confirm.button(QMessageBox::No)->setText("Отмена");
    confirm.setDefaultButton(QMessageBox::No);
    if (confirm.exec() == QMessageBox::Yes)
    {
        if (databaseCatalog)
            database.remove(databaseCatalog, code);
        else
            deleteCatalogRecord(catalog, code);
        refresh();
    }
}

void MainWindow::findBook()
{
    const int code = askCode("Найти издание");
    if (!code)
        return;
    const auto book = requireBook(code);
    {
        QSignalBlocker block(filter);
        filter->clear();
    }
    table->setSortingEnabled(false);
    table->setRowCount(0);
    showBook(book);
    table->setSortingEnabled(!databaseCatalog);
    pager->hide();
    table->selectRow(0);
    statusBar()->showMessage(QString("Найдено издание с кодом %1").arg(code));
}

void MainWindow::calculate()
{
    const int code = askCode("Рассчитать стоимость печати");
    if (!code)
        return;
    const auto book = requireBook(code);
    if (!askRates(this, "Тарифы печати", rates))
        return;
    const auto cost = printingCost(book, rates);
    QMessageBox::information(this, "Стоимость печати",
        QString("За экземпляр: %1\nЗа тираж (%2 экз.): %3")
            .arg(rubles(cost.copy)).arg(book.printRun).arg(rubles(cost.run)));
}

void MainWindow::saveBudget()
{
    std::int64_t limit;
    if (!askRates(this, "Список по бюджету", rates, &limit))
        return;
    const auto path = newPath("Сохранить список по бюджету", fileFilter, "bin");
    if (path.isEmpty())
        return;
    const int count = saveBudgetList([this](const BookVisitor& visit) { visitCurrentCatalog(visit); },
                                     path.toStdString(), rates, limit);
    statusBar()->showMessage(QString("Список сохранён. Изданий: %1").arg(count));
}

void MainWindow::backup()
{
    const auto path = newPath("Сделать резервную копию", fileFilter, "bin");
    if (!path.isEmpty())
    {
        if (databaseCatalog)
            saveCatalogFile(path.toStdString(), [this](const BookVisitor& visit) { visitCurrentCatalog(visit); });
        else
            backupCatalog(catalog, path.toStdString());
        statusBar()->showMessage("Резервная копия сохранена.");
    }
}



void MainWindow::openBudget(const QString& path)
{
    QDialog dialog(this);
    dialog.setWindowTitle("Список по бюджету");
    dialog.resize(780, 400);
    QVBoxLayout layout(&dialog);
    auto* list = new QTableWidget(0, 6);
    list->setHorizontalHeaderLabels({"Код", "Название", "Автор", "Тираж",
                                     "За экземпляр", "За тираж"});
    list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    list->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    list->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    layout.addWidget(list);
    readBudgetList(path.toStdString(), [&](const BookRecord& book, PrintCost cost) {
        const QString values[] = {QString::number(book.code), QString::fromStdString(book.title),
                                  QString::fromStdString(book.author), QString::number(book.printRun),
                                  rubles(cost.copy), rubles(cost.run)};
        const int row = list->rowCount();
        list->insertRow(row);
        for (int column = 0; column < list->columnCount(); ++column)
            list->setItem(row, column, new QTableWidgetItem(values[column]));
    });
    auto* buttons = new QDialogButtonBox;
    auto* exportButton = buttons->addButton("Экспорт в CSV…", QDialogButtonBox::ActionRole);
    auto* close = buttons->addButton("Закрыть", QDialogButtonBox::RejectRole);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(exportButton, &QPushButton::clicked, &dialog, [this, &dialog, path] {
        try
        {
            const auto destination = newPath("Экспорт списка по бюджету", csvFilter, "csv");
            if (destination.isEmpty())
                return;
            exportBudgetCsv(path.toStdString(), destination.toStdString());
            QMessageBox::information(&dialog, "Экспорт", "Список сохранён в CSV.");
        }
        catch (const std::exception& error)
        {
            QMessageBox::critical(&dialog, "Ошибка экспорта", QString::fromUtf8(error.what()));
        }
    });
    layout.addWidget(buttons);
    dialog.exec();
}
