#include "catalog.h"

#include <exception>
#include <filesystem>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace std;

void showMenu();

bool parseNumber(const string& line, int minimum, int maximum, int& value)
{
    istringstream input(line);
    char extra;
    return (input >> value) && !(input >> extra) &&
           value >= minimum && value <= maximum;
}

bool readBookNumber(const string& prompt, int minimum, int& value)
{
    while (true)
    {
        cout << prompt;
        string line;
        if (!getline(cin, line) || line.empty())
        {
            return false;
        }

        if (parseNumber(line, minimum, numeric_limits<int>::max(), value))
        {
            return true;
        }

        cout << "Введите целое число не меньше " << minimum
             << ", или оставьте строку пустой для отмены.\n";
    }
}

bool readBookText(const string& prompt, string& value)
{
    while (true)
    {
        cout << prompt;
        if (!getline(cin, value) || value.empty())
        {
            return false;
        }

        if (value.find_first_not_of(" \t\r") != string::npos &&
            value.size() <= 4096)
        {
            return true;
        }

        cout << "Введите непустой текст разумной длины "
             << "или оставьте строку пустой для отмены.\n";
    }
}

bool readBook(BookRecord& book)
{
    cout << "Добавление издания. Пустая строка в любом поле — отмена.\n";

    if (!readBookNumber("Код издания: ", 1, book.code) ||
        !readBookText("Название: ", book.title) ||
        !readBookText("Автор: ", book.author) ||
        !readBookNumber("Чёрно-белых страниц: ", 0, book.blackAndWhitePages))
    {
        return false;
    }

    const int minimumColorPages = book.blackAndWhitePages == 0 ? 1 : 0;
    return readBookNumber("Цветных страниц: ", minimumColorPages, book.colorPages) &&
           readBookNumber("Тираж: ", 1, book.printRun);
}

filesystem::path resolveCatalogPath(const string& path, bool creating)
{
    error_code error;
    const auto workingFolder = filesystem::current_path(error);
    if (error)
    {
        throw runtime_error("Не удалось определить рабочую папку.");
    }

    const filesystem::path requested(path);
    const auto name = requested.filename();
    if (name.empty() || name == "." || name == "..")
    {
        throw runtime_error("Укажите имя файла каталога.");
    }

    filesystem::path resolved;
    if (creating)
    {
        const auto parent = requested.has_parent_path()
            ? requested.parent_path()
            : filesystem::path(".");
        const auto folder = filesystem::canonical(parent, error);
        if (error)
        {
            throw runtime_error("Не удалось открыть папку для нового файла.");
        }
        resolved = folder / name;
    }
    else
    {
        resolved = filesystem::canonical(requested, error);
        if (error)
        {
            throw runtime_error("Не удалось найти файл. Проверьте путь и права доступа.");
        }
    }

    const auto relative = resolved.lexically_relative(workingFolder);
    if (relative.empty() || relative == "." || *relative.begin() == "..")
    {
        throw runtime_error("Укажите файл внутри рабочей папки.");
    }

    if (!creating && !filesystem::is_regular_file(resolved, error))
    {
        throw runtime_error("Не удалось открыть каталог. Укажите обычный файл.");
    }

    return resolved;
}

int main()
{
    cout << "КАТАЛОГ ИЗДАТЕЛЬСТВА\n";
    showMenu();

    string activeCatalog;
    string line;
    while (true)
    {
        cout << "\nТекущий каталог: "
             << (activeCatalog.empty() ? "не выбран" : activeCatalog)
             << "\nВыберите команду: ";

        if (!getline(cin, line))
        {
            break;
        }

        int command;
        if (!parseNumber(line, 0, 12, command))
        {
            cout << "Введите число от 0 до 12.\n";
            continue;
        }

        if (command == 0)
        {
            break;
        }

        try
        {
            if (command == 1 || command == 2)
            {
                const bool creating = command == 1;
                cout << (creating ? "Путь к новому файлу: "
                                  : "Путь к существующему файлу: ");

                string path;
                if (!getline(cin, path))
                {
                    break;
                }

                if (path.empty())
                {
                    cout << "Операция отменена.\n";
                    continue;
                }

                const string catalogPath = resolveCatalogPath(path, creating).string();
                if (creating)
                {
                    createCatalog(catalogPath);
                }
                else
                {
                    checkCatalog(catalogPath);
                }

                activeCatalog = catalogPath;
                cout << (creating ? "Пустой каталог создан и открыт.\n"
                                  : "Каталог открыт.\n");
            }
            else if (command == 3 || command == 4)
            {
                if (activeCatalog.empty())
                {
                    cout << "Сначала создайте каталог командой 1 "
                         << "или откройте его командой 2.\n";
                    continue;
                }

                if (command == 3)
                {
                    showCatalog(activeCatalog, cout);
                }
                else
                {
                    BookRecord book{};
                    if (!readBook(book))
                    {
                        cout << "Добавление отменено.\n";
                        continue;
                    }

                    addCatalogRecord(activeCatalog, book);
                    cout << "Издание добавлено. Код: " << book.code << ".\n";
                }
            }
            else
            {
                cout << "Команда " << command << " пока в разработке.\n";
            }
        }
        catch (const exception& error)
        {
            cout << error.what() << '\n';
        }
    }

    cout << "Работа завершена.\n";
    return 0;
}