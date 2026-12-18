#pragma once

#include "catalog.h"

#include <QSqlDatabase>
#include <QStringList>
#include <QVariant>

class QSqlQuery;

class PostgresCatalog
{
public:
    PostgresCatalog() = default;
    ~PostgresCatalog();
    PostgresCatalog(const PostgresCatalog&) = delete;
    PostgresCatalog& operator=(const PostgresCatalog&) = delete;

    QStringList names();
    int open(const QString& name);
    int create(const QString& name);
    int importFile(const QString& name, const std::string& path);

    std::optional<BookRecord> find(int catalogId, int code);
    void add(int catalogId, const BookRecord& book);
    void update(int catalogId, int code, const BookRecord& book);
    void remove(int catalogId, int code);
    void visit(int catalogId, const BookVisitor& visitor);
    bool visitPage(int catalogId, const QString& filter, int column, Qt::SortOrder order,
                   int offset, int limit, const BookVisitor& visitor);

private:
    void connect();
    QSqlQuery query(const QString& sql, const QVariantList& values, const char* message,
                    const char* duplicate = nullptr);
    QSqlDatabase database;
};
