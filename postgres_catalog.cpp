#include "postgres_catalog.h"

#include <QDir>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <stdexcept>

namespace
{
    constexpr auto insertBook =
        "INSERT INTO publisher.editions "
        "(catalog_id, code, title, author, mono_pages, color_pages, print_run) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)";
    constexpr auto selectBooks =
        "SELECT code, title, author, mono_pages, color_pages, print_run "
        "FROM publisher.editions WHERE catalog_id = ?";
    constexpr auto duplicateCode = "В этом каталоге уже есть издание с таким кодом.";
    constexpr auto missingBook = "Издание с таким кодом не найдено.";
    constexpr auto readError = "Не удалось прочитать издания из PostgreSQL.";

    [[noreturn]] void sqlError(const QSqlError& error, const char* message, const char* duplicate = nullptr)
    {
        if (duplicate && error.nativeErrorCode() == "23505")
            throw std::runtime_error(duplicate);
        if (error.nativeErrorCode() == "23514" || error.nativeErrorCode() == "22021")
            throw std::runtime_error("Проверьте данные: код, название, автора, количество страниц и тираж.");
        throw std::runtime_error(message);
    }

    QString databaseText(const std::string& text)
    {
        const auto result = QString::fromStdString(text);
        if (result.toStdString() != text || result.contains(QChar::Null))
            throw std::runtime_error("Название и автор должны быть корректным текстом UTF-8.");
        return result;
    }

    QVariantList bookValues(int catalogId, const BookRecord& book)
    {
        return {catalogId, book.code, databaseText(book.title), databaseText(book.author),
                book.blackAndWhitePages, book.colorPages, book.printRun};
    }

    BookRecord readBook(const QSqlQuery& rows)
    {
        return {rows.value(0).toInt(), rows.value(1).toString().toStdString(),
                rows.value(2).toString().toStdString(), rows.value(3).toInt(),
                rows.value(4).toInt(), rows.value(5).toInt()};
    }
}

PostgresCatalog::~PostgresCatalog()
{
    if (database.isValid())
    {
        const auto connection = database.connectionName();
        database = {};
        QSqlDatabase::removeDatabase(connection);
    }
}

void PostgresCatalog::connect()
{
    if (database.isOpen())
        return;
    if (!database.isValid())
    {
        if (!QSqlDatabase::isDriverAvailable("QPSQL"))
            throw std::runtime_error("Установите драйвер PostgreSQL для Qt (libqt6sql6-psql).");
        database = QSqlDatabase::addDatabase("QPSQL", QUuid::createUuid().toString());
    }

    const auto socket = qEnvironmentVariable("PUBLISHER_PG_SOCKET", "/var/run/postgresql");
    bool portOk = false;
    const int port = qEnvironmentVariable("PUBLISHER_PG_PORT", "5432").toInt(&portOk);
    if (!socket.startsWith('/') || !portOk || port < 1 || port > 65535)
        throw std::runtime_error("Проверьте путь к сокету и порт PostgreSQL.");
    database.setHostName(socket);
    database.setPort(port);
    database.setDatabaseName("publisher_catalog");
    database.setUserName(qEnvironmentVariable("PUBLISHER_PG_USER"));
    database.setConnectOptions("connect_timeout=3");
    if (!database.open())
        throw std::runtime_error("Не удалось открыть базу publisher_catalog. "
                                 "Проверьте, запущен ли PostgreSQL и выполнена ли настройка базы.");
}

QSqlQuery PostgresCatalog::query(const QString& sql, const QVariantList& values,
                                const char* message, const char* duplicate)
{
    connect();
    QSqlQuery result(database);
    if (!result.prepare(sql))
        sqlError(result.lastError(), message, duplicate);
    for (const auto& value : values)
        result.addBindValue(value);
    if (!result.exec())
        sqlError(result.lastError(), message, duplicate);
    return result;
}

QStringList PostgresCatalog::names()
{
    auto rows = query("SELECT name FROM publisher.catalogs ORDER BY name", {},
                      "Не удалось получить список каталогов PostgreSQL. Проверьте настройку базы.");
    QStringList result;
    while (rows.next())
        result.append(rows.value(0).toString());
    return result;
}

int PostgresCatalog::open(const QString& name)
{
    auto rows = query("SELECT id FROM publisher.catalogs WHERE name = ?", {name},
                      "Не удалось открыть каталог в PostgreSQL.");
    if (!rows.next())
        throw std::runtime_error("Каталог с таким названием не найден.");
    return rows.value(0).toInt();
}

int PostgresCatalog::create(const QString& name)
{
    if (name.trimmed().isEmpty() || name.toUtf8().size() > 120 || name.contains(QChar::Null))
        throw std::runtime_error("Укажите название каталога. Оно может занимать до 120 байт.");
    auto rows = query("INSERT INTO publisher.catalogs (name) VALUES (?) "
                      "ON CONFLICT (name) DO NOTHING RETURNING id", {name},
                      "Не удалось создать каталог в PostgreSQL.");
    if (!rows.next())
        throw std::runtime_error("Каталог с таким названием уже существует. Выберите другое название.");
    return rows.value(0).toInt();
}

int PostgresCatalog::importFile(const QString& name, const std::string& path)
{
    connect();
    QSqlQuery insertion(database);
    if (!database.transaction())
        throw std::runtime_error("Не удалось начать импорт каталога.");
    try
    {
        const int id = create(name);
        if (!insertion.prepare(insertBook))
            sqlError(insertion.lastError(), "Не удалось подготовить импорт изданий.");
        visitCatalog(path, [&](const BookRecord& book) {
            const auto values = bookValues(id, book);
            for (int i = 0; i < values.size(); ++i)
                insertion.bindValue(i, values.at(i));
            if (!insertion.exec())
                sqlError(insertion.lastError(), "Не удалось импортировать издание.", duplicateCode);
        });
        if (!database.commit())
            throw std::runtime_error("Не удалось сохранить импортированный каталог.");
        return id;
    }
    catch (...)
    {
        database.rollback();
        throw;
    }
}

std::optional<BookRecord> PostgresCatalog::find(int catalogId, int code)
{
    auto rows = query(QString(selectBooks) + " AND code = ?", {catalogId, code}, readError);
    if (rows.next())
        return readBook(rows);
    return std::nullopt;
}

void PostgresCatalog::add(int catalogId, const BookRecord& book)
{
    query(insertBook, bookValues(catalogId, book),
          "Не удалось добавить издание в PostgreSQL.", duplicateCode);
}

void PostgresCatalog::update(int catalogId, int code, const BookRecord& book)
{
    auto rows = query("UPDATE publisher.editions SET code = ?, title = ?, author = ?, "
                      "mono_pages = ?, color_pages = ?, print_run = ? "
                      "WHERE catalog_id = ? AND code = ?",
                      {book.code, databaseText(book.title), databaseText(book.author),
                       book.blackAndWhitePages, book.colorPages, book.printRun, catalogId, code},
                      "Не удалось изменить издание в PostgreSQL.", duplicateCode);
    if (rows.numRowsAffected() == 0)
        throw std::runtime_error(missingBook);
}

void PostgresCatalog::remove(int catalogId, int code)
{
    auto rows = query("DELETE FROM publisher.editions WHERE catalog_id = ? AND code = ?",
                      {catalogId, code}, "Не удалось удалить издание из PostgreSQL.");
    if (rows.numRowsAffected() == 0)
        throw std::runtime_error(missingBook);
}

void PostgresCatalog::visit(int catalogId, const BookVisitor& visitor)
{
    // Неподготовленный запрос в QPSQL позволяет читать результат последовательно.
    // Идентификатор уже имеет целочисленный тип и получен от базы.
    connect();
    QSqlQuery rows(database);
    rows.setForwardOnly(true);
    if (!rows.exec(QString(selectBooks).replace('?', QString::number(catalogId)) + " ORDER BY code"))
        sqlError(rows.lastError(), readError);
    while (rows.next())
        visitor(readBook(rows));
    if (rows.lastError().isValid())
        sqlError(rows.lastError(), readError);
}

bool PostgresCatalog::visitPage(int catalogId, const QString& filter, int column, Qt::SortOrder order,
                                int offset, int limit, const BookVisitor& visitor)
{
    static const QString columns[] = {"code", "lower(title)", "lower(author)",
                                      "mono_pages", "color_pages", "print_run"};
    auto sql = QString(selectBooks);
    QVariantList values{catalogId};
    if (!filter.isEmpty())
    {
        sql += " AND (strpos(lower(title), lower(?)) > 0 OR strpos(lower(author), lower(?)) > 0)";
        values << filter << filter;
    }
    sql += " ORDER BY " + columns[column >= 0 && column < 6 ? column : 0];
    sql += order == Qt::DescendingOrder ? " DESC" : " ASC";
    if (column > 0 && column < 6)
        sql += ", code";
    sql += " LIMIT ? OFFSET ?";
    values << (limit + 1) << offset;
    auto rows = query(sql, values, readError);
    int count = 0;
    while (rows.next())
    {
        if (count++ == limit)
            return true;
        visitor(readBook(rows));
    }
    return false;
}
