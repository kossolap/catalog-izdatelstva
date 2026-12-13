#include "auth.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QInputDialog>
#include <QLineEdit>
#include <QLockFile>
#include <QMessageBox>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <stdexcept>

namespace
{
    constexpr auto iterations = 600000;
    constexpr auto header = "PUBAUTH1";

    QByteArray derive(const QString& password, const QByteArray& salt)
    {
        return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,
                                                   password.toUtf8(), salt, iterations, 32);
    }
}

void Auth::createPassword(const QString& path, const QString& password)
{
    if (password.size() < 8)
        throw std::runtime_error("Используйте не менее восьми символов.");
    QLockFile lock(path + ".lock");
    if (!lock.tryLock(0) || QFileInfo::exists(path))
        throw std::runtime_error("Пароль уже задан или задаётся в другом окне.");

    QByteArray salt(16, 0);
    for (auto& byte : salt)
        byte = static_cast<char>(QRandomGenerator::system()->bounded(256));

    QSaveFile file(path);
    const auto digest = derive(password, salt);
    const auto data = QByteArray(header) + salt + digest;
    if (digest.size() != 32 || !file.open(QIODevice::WriteOnly) ||
        !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) ||
        file.write(data) != data.size() || !file.commit())
        throw std::runtime_error("Не удалось сохранить хеш пароля.");
}

bool Auth::verifyPassword(const QString& path, const QString& password)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error("Не удалось прочитать файл пароля.");
    const auto data = file.read(57);
    if (data.size() != 56 || !data.startsWith(header))
        throw std::runtime_error("Файл пароля повреждён.");

    const auto digest = derive(password, data.mid(8, 16));
    if (digest.size() != 32)
        throw std::runtime_error("Не удалось вычислить хеш пароля.");
    unsigned char difference = 0;
    for (int i = 0; i < 32; ++i)
        difference |= static_cast<unsigned char>(digest[i] ^ data[i + 24]);
    return difference == 0;
}

bool Auth::signIn()
{
    const auto folder = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    const auto path = QDir(folder).filePath("password.bin");
    try
    {
        if (folder.isEmpty() || !QDir().mkpath(folder))
            throw std::runtime_error("Не удалось создать папку для файла пароля.");
        while (true)
        {
            const bool setup = !QFileInfo::exists(path);
            bool ok = false;
            const auto password = QInputDialog::getText(
                nullptr, setup ? "Создание пароля" : "Вход в каталог издательства",
                setup ? "Придумайте пароль (от 8 символов)" : "Пароль",
                QLineEdit::Password, {}, &ok);
            if (!ok)
                return false;
            if (setup)
            {
                if (password.size() < 8)
                {
                    QMessageBox::warning(nullptr, "Создание пароля", "Используйте не менее восьми символов.");
                    continue;
                }
                const auto confirmation = QInputDialog::getText(
                    nullptr, "Создание пароля", "Повторите пароль",
                    QLineEdit::Password, {}, &ok);
                if (!ok)
                    return false;
                if (confirmation != password)
                {
                    QMessageBox::warning(nullptr, "Создание пароля", "Введённые пароли различаются.");
                    continue;
                }
                createPassword(path, password);
            }
            if (verifyPassword(path, password))
                return true;
            QMessageBox::warning(nullptr, "Вход", "Неверный пароль.");
        }
    }
    catch (const std::exception& error)
    {
        QMessageBox::critical(nullptr, "Вход", QString::fromUtf8(error.what()));
        return false;
    }
}
