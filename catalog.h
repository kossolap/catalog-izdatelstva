#ifndef CATALOG_H
#define CATALOG_H

#include "record.h"

#include <iosfwd>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

using namespace std;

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

void writeNewBinaryFile(const string& path, string_view header,
                        const function<void(ostream&)>& write);

#endif

