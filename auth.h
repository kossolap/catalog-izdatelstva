#pragma once

#include <QString>

namespace Auth
{
    void createPassword(const QString& path, const QString& password);
    bool verifyPassword(const QString& path, const QString& password);
    bool signIn();
}
