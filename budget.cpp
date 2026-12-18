#include "budget.h"
#include "catalog.h"

#include <fstream>
#include <limits>
#include <stdexcept>

using namespace std;

namespace
{
constexpr char header[] = "PBL1";
constexpr int64_t maxAmount = numeric_limits<int64_t>::max();

int64_t multiply(int64_t first, int64_t second)
{
    if (first < 0 || second < 0 || (first != 0 && second > maxAmount / first))
    {
        throw runtime_error("Сумма слишком велика. Уменьшите цену страницы или тираж.");
    }
    return first * second;
}

void writeAmount(ostream& target, int64_t amount)
{
    for (int byte = 0; byte < 8; ++byte)
    {
        target.put(static_cast<char>(amount & 0xFF));
        amount >>= 8;
    }
}

int64_t readAmount(istream& source)
{
    uint64_t amount = 0;
    for (int byte = 0; byte < 8; ++byte)
    {
        const int next = source.get();
        if (next == char_traits<char>::eof())
        {
            throw runtime_error("Не удалось прочитать стоимость из списка.");
        }
        amount |= static_cast<uint64_t>(next) << (8 * byte);
    }
    if (amount > static_cast<uint64_t>(maxAmount))
    {
        throw runtime_error("Стоимость в файле выходит за допустимые пределы.");
    }
    return static_cast<int64_t>(amount);
}
}


int saveBudgetList(const string& catalog, const string& destination,
                   PrintRates rates, int64_t limit)
{
    return saveBudgetList([&](const BookVisitor& visit) { visitCatalog(catalog, visit); },
                          destination, rates, limit);
}

int saveBudgetList(const CatalogReader& read, const string& destination,
                   PrintRates rates, int64_t limit)
{
    int count = 0;
    writeNewBinaryFile(destination, header, [&](ostream& target) {
        read([&](const BookRecord& book) {
            const auto copy = printingCopyCost(book, rates);
            if (copy > limit / book.printRun)
                return;
            writeRecord(target, book);
            writeAmount(target, copy);
            writeAmount(target, copy * book.printRun);
            ++count;
        });
    });
    return count;
}

void readBudgetList(const string& path, const function<void(const BookRecord&, PrintCost)>& visit)
{
    ifstream source(path, ios::binary);
    if (!source)
    {
        throw runtime_error("Не удалось открыть список по бюджету.");
    }
    char signature[4]{};
    if (!source.read(signature, sizeof(signature)) || string(signature, sizeof(signature)) != header)
    {
        throw runtime_error("Неверный формат списка по бюджету.");
    }
    BookRecord book{};
    while (readRecord(source, book))
    {
        const auto perCopy = readAmount(source);
        const auto total = readAmount(source);
        if (multiply(perCopy, book.printRun) != total)
        {
            throw runtime_error("Суммы в сохранённом списке не согласованы.");
        }
        visit(book, {perCopy, total});
    }
}

namespace
{
    void writeCsvText(ostream& target, string_view value)
    {
        target.put('"');
        const auto start = value.find_first_not_of(" \t\r\n");
        if (!value.empty() && (value.front() == '\t' || value.front() == '\r' ||
            value.front() == '\n' || (start != string_view::npos &&
            string_view("=+-@").find(value[start]) != string_view::npos)))
            target.put('\'');
        for (const char c : value)
        {
            if (c == '"')
                target.put('"');
            target.put(c);
        }
        target.put('"');
    }

    void writeCsvPrice(ostream& target, int64_t cents)
    {
        target << cents / 100 << ',' << cents / 10 % 10 << cents % 10;
    }
}

void exportBudgetCsv(const string& path, const string& destination)
{
    writeNewBinaryFile(destination, "\xEF\xBB\xBF", [&](ostream& target) {
        target << "Код издания;Название;Автор;Тираж;За экземпляр, руб.;За тираж, руб.\r\n";
        readBudgetList(path, [&](const BookRecord& book, PrintCost cost) {
            target << book.code << ';';
            writeCsvText(target, book.title);
            target.put(';');
            writeCsvText(target, book.author);
            target << ';' << book.printRun << ';';
            writeCsvPrice(target, cost.copy);
            target.put(';');
            writeCsvPrice(target, cost.run);
            target << "\r\n";
        });
    });
}
