#include "catalog.h"
#include "record.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>

using namespace std;

namespace
{
    const char catalogHeader[] = {'P', 'U', 'B', 'C', 1};
    using TableRow = array<string, 6>;
    using ColumnWidths = array<size_t, 6>;

    ifstream openCatalogFile(const string& path)
    {
        ifstream file(path, ios::binary);
        if (!file)
        {
            throw runtime_error("Не удалось открыть каталог. Проверьте путь и права доступа.");
        }

        char header[sizeof(catalogHeader)]{};
        file.read(header, sizeof(header));

        if (file.bad())
        {
            throw runtime_error("Не удалось прочитать файл каталога.");
        }

        if (file.gcount() != static_cast<streamsize>(sizeof(header)) ||
            string(header, sizeof(header)) != string(catalogHeader, sizeof(catalogHeader)))
        {
            throw runtime_error("У файла неверный формат каталога.");
        }

        return file;
    }

    size_t textWidth(const string& text)
    {
        size_t width = 0;
        for (unsigned char byte : text)
        {
            // Считаем начало каждого символа, чтобы русская буква занимала одну позицию.
            if ((byte & 0xC0) != 0x80)
            {
                ++width;
            }
        }
        return width;
    }

    TableRow makeRow(const BookRecord& book)
    {
        return {to_string(book.code), book.title, book.author,
                to_string(book.blackAndWhitePages), to_string(book.colorPages),
                to_string(book.printRun)};
    }

    void measureRow(const TableRow& row, ColumnWidths& widths)
    {
        for (size_t column = 0; column < row.size(); ++column)
        {
            widths[column] = max(widths[column], textWidth(row[column]));
        }
    }

    void printRow(ostream& output, const TableRow& row, const ColumnWidths& widths)
    {
        for (size_t column = 0; column < row.size(); ++column)
        {
            output << row[column];
            if (column + 1 < row.size())
            {
                output << string(widths[column] - textWidth(row[column]), ' ')
                       << " | ";
            }
        }
        output << '\n';
    }
}

void createCatalog(const string& path)
{
    FILE* file = fopen(path.c_str(), "wbx");
    if (file == nullptr)
    {
        if (errno == EEXIST)
        {
            throw runtime_error("По этому пути уже есть файл. Выберите другое имя.");
        }

        throw runtime_error("Не удалось создать файл. Проверьте путь и права доступа.");
    }

    const bool written =
        fwrite(catalogHeader, 1, sizeof(catalogHeader), file) == sizeof(catalogHeader);
    const bool closed = fclose(file) == 0;

    if (!written || !closed)
    {
        remove(path.c_str());
        throw runtime_error("Не удалось сохранить новый каталог.");
    }
}

void checkCatalog(const string& path)
{
    auto file = openCatalogFile(path);
    BookRecord book{};
    while (readRecord(file, book))
    {
        // Проверяем каждую запись перед открытием каталога.
    }
}

void showCatalog(const string& path, ostream& output)
{
    auto file = openCatalogFile(path);
    const auto firstRecordPosition = file.tellg();
    BookRecord book{};

    if (!readRecord(file, book))
    {
        output << "В каталоге пока нет изданий. Чтобы добавить книгу, выберите 4.\n";
        return;
    }

    const TableRow headings = {"Код", "Название", "Автор", "Ч/б стр.", "Цвет. стр.", "Тираж"};
    ColumnWidths widths{};
    measureRow(headings, widths);

    do
    {
        measureRow(makeRow(book), widths);
    }
    while (readRecord(file, book));

    file.clear();
    file.seekg(firstRecordPosition);
    if (!file)
    {
        throw runtime_error("Не удалось вернуться к началу списка изданий.");
    }

    const bool boldHeader = &output == &cout && isatty(STDOUT_FILENO);
    if (boldHeader)
    {
        output << "\033[1m";
    }

    printRow(output, headings, widths);

    if (boldHeader)
    {
        output << "\033[0m";
    }

    size_t dividerWidth = (widths.size() - 1) * 3;
    for (size_t width : widths)
    {
        dividerWidth += width;
    }
    output << string(dividerWidth, '-') << '\n';

    while (readRecord(file, book))
    {
        printRow(output, makeRow(book), widths);
    }
}

namespace
{
    // Блокируем папку: после атомарной замены у файла будет другой inode.
    class CatalogWriteLock
    {
    public:
        explicit CatalogWriteLock(const string& path)
        {
            auto parent = filesystem::path(path).parent_path();
            fd = open(parent.empty() ? "." : parent.c_str(), O_RDONLY | O_DIRECTORY);
            if (fd < 0 || flock(fd, LOCK_EX) != 0)
            {
                if (fd >= 0)
                    close(fd);
                throw runtime_error("Не удалось заблокировать папку каталога для записи.");
            }
        }

        ~CatalogWriteLock() { close(fd); }
        CatalogWriteLock(const CatalogWriteLock&) = delete;
        CatalogWriteLock& operator=(const CatalogWriteLock&) = delete;

    private:
        int fd;
    };

    void writeCatalogFile(const string& path, bool replace,
                          const function<void(ostream&)>& write,
                          string_view header = {catalogHeader, sizeof(catalogHeader)})
    {
        string temporaryPath = path + ".tmp.XXXXXX";
        const int fd = mkstemp(temporaryPath.data());
        if (fd < 0)
            throw runtime_error("Не удалось создать временный файл.");

        try
        {
            struct stat original{};
            const bool modeSet = !replace ||
                (stat(path.c_str(), &original) == 0 &&
                 fchmod(fd, original.st_mode & 0777) == 0);
            const int closed = close(fd);
            if (!modeSet || closed != 0)
                throw runtime_error("Не удалось подготовить временный файл.");

            ofstream target(temporaryPath, ios::binary | ios::trunc);
            if (!target)
                throw runtime_error("Не удалось открыть временный файл.");
            target.write(header.data(), header.size());
            write(target);
            target.close();
            if (!target)
                throw runtime_error("Не удалось сохранить каталог.");

            if (replace)
            {
                if (rename(temporaryPath.c_str(), path.c_str()) != 0)
                    throw runtime_error("Не удалось заменить каталог.");
            }
            else if (link(temporaryPath.c_str(), path.c_str()) != 0)
            {
                throw runtime_error("Не удалось сохранить файл. Проверьте права и имя файла.");
            }
        }
        catch (...)
        {
            remove(temporaryPath.c_str());
            throw;
        }
        remove(temporaryPath.c_str());
    }

    void changeCatalog(const string& path, optional<int> code, const BookRecord* replacement)
    {
        CatalogWriteLock lock(path);
        auto source = openCatalogFile(path);
        writeCatalogFile(path, true, [&](ostream& target) {
            bool found = false;
            BookRecord book{};
            while (readRecord(source, book))
            {
                if (code && book.code == *code)
                {
                    if (found)
                        throw runtime_error("В каталоге несколько изданий с этим кодом.");
                    found = true;
                    if (replacement)
                        writeRecord(target, *replacement);
                    continue;
                }

                if (replacement && book.code == replacement->code)
                    throw runtime_error("Издание с таким кодом уже есть в каталоге.");
                writeRecord(target, book);
            }
            if (code && !found)
                throw runtime_error("Издание с таким кодом не найдено.");
            if (!code && replacement)
                writeRecord(target, *replacement);
        });
    }
}

void addCatalogRecord(const string& path, const BookRecord& newBook)
{
    changeCatalog(path, nullopt, &newBook);
}

void updateCatalogRecord(const string& path, int code, const BookRecord& book)
{
    changeCatalog(path, code, &book);
}

void deleteCatalogRecord(const string& path, int code)
{
    changeCatalog(path, code, nullptr);
}

optional<BookRecord> findCatalogRecord(const string& path, int code)
{
    auto file = openCatalogFile(path);
    BookRecord book{};
    while (readRecord(file, book))
    {
        if (book.code == code)
            return book;
    }
    return nullopt;
}

void visitCatalog(const string& path, const function<void(const BookRecord&)>& visit)
{
    auto file = openCatalogFile(path);
    BookRecord book{};
    while (readRecord(file, book))
        visit(book);
}

void saveCatalogSubset(const string& source, const string& target,
                       const function<bool(const BookRecord&)>& include)
{
    writeCatalogFile(target, false, [&](ostream& output) {
        visitCatalog(source, [&](const BookRecord& book) {
            if (include(book))
                writeRecord(output, book);
        });
    });
}

void backupCatalog(const string& source, const string& target)
{
    saveCatalogSubset(source, target, [](const BookRecord&) { return true; });
}



void writeNewBinaryFile(const string& path, string_view header,
                        const function<void(ostream&)>& write)
{
    writeCatalogFile(path, false, write, header);
}
