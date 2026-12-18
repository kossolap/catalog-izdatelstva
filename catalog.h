#ifndef CATALOG_H
#define CATALOG_H

#include "record.h"

#include <iosfwd>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

using namespace std;

using BookVisitor = function<void(const BookRecord&)>;
using CatalogReader = function<void(const BookVisitor&)>;

void createCatalog(const string& path);
void checkCatalog(const string& path);
void showCatalog(const string& path, ostream& output);
void addCatalogRecord(const string& path, const BookRecord& newBook);

void visitCatalog(const string& path, const function<void(const BookRecord&)>& visit);
optional<BookRecord> findCatalogRecord(const string& path, int code);
void updateCatalogRecord(const string& path, int code, const BookRecord& book);
void deleteCatalogRecord(const string& path, int code);
void saveCatalogSubset(const string& source, const string& target,
                       const function<bool(const BookRecord&)>& include);
void backupCatalog(const string& source, const string& target);
void saveCatalogFile(const string& target, const CatalogReader& read);

void writeNewBinaryFile(const string& path, string_view header,
                        const function<void(ostream&)>& write);

#endif

