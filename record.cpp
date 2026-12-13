#include "record.h"

#include <cstdint>
#include <istream>
#include <limits>
#include <ostream>
#include <stdexcept>

using namespace std;

namespace
{
    constexpr uint32_t maxTextBytes = 4096;

    void writeNumber(ostream& file, uint32_t value)
    {
        for (int byte = 0; byte < 4; ++byte)
        {
            file.put(static_cast<char>(value & 0xFF));
            value >>= 8;
        }
    }

    uint32_t readNumber(istream& file)
    {
        uint32_t value = 0;
        for (int byte = 0; byte < 4; ++byte)
        {
            const int next = file.get();
            if (next == char_traits<char>::eof())
            {
                throw runtime_error("Не удалось прочитать число из записи.");
            }

            value |= static_cast<uint32_t>(next) << (8 * byte);
        }
        return value;
    }

    int readInt(istream& file)
    {
        const uint32_t value = readNumber(file);
        if (value > static_cast<uint32_t>(numeric_limits<int>::max()))
        {
            throw runtime_error("В записи слишком большое число.");
        }
        return static_cast<int>(value);
    }

    void writeText(ostream& file, const string& text)
    {
        writeNumber(file, static_cast<uint32_t>(text.size()));
        file.write(text.data(), text.size());
    }

    string readText(istream& file)
    {
        const uint32_t size = readNumber(file);
        if (size == 0 || size > maxTextBytes)
        {
            throw runtime_error("В записи указана недопустимая длина текста.");
        }

        string text(size, '\0');
        if (!file.read(text.data(), size))
        {
            throw runtime_error("Не удалось прочитать текст из записи.");
        }
        return text;
    }

    void validateRecord(const BookRecord& book)
    {
        if (book.code <= 0 || book.printRun <= 0 ||
            book.blackAndWhitePages < 0 || book.colorPages < 0 ||
            (book.blackAndWhitePages == 0 && book.colorPages == 0))
        {
            throw runtime_error("Проверьте код, количество страниц и тираж.");
        }

        if (book.title.empty() || book.author.empty() ||
            book.title.size() > maxTextBytes || book.author.size() > maxTextBytes)
        {
            throw runtime_error("Проверьте длину названия и имени автора.");
        }
    }
}

void writeRecord(ostream& file, const BookRecord& book)
{
    validateRecord(book);

    writeNumber(file, book.code);
    writeText(file, book.title);
    writeText(file, book.author);
    writeNumber(file, book.blackAndWhitePages);
    writeNumber(file, book.colorPages);
    writeNumber(file, book.printRun);

    if (!file)
    {
        throw runtime_error("Не удалось записать издание.");
    }
}

bool readRecord(istream& file, BookRecord& book)
{
    if (file.peek() == char_traits<char>::eof())
    {
        if (file.eof() && !file.bad())
        {
            return false;
        }
        throw runtime_error("Не удалось прочитать каталог.");
    }

    BookRecord next{};
    next.code = readInt(file);
    next.title = readText(file);
    next.author = readText(file);
    next.blackAndWhitePages = readInt(file);
    next.colorPages = readInt(file);
    next.printRun = readInt(file);
    validateRecord(next);

    book = next;
    return true;
}