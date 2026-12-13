#include "auth.h"
#include "mainwindow.h"
#include <QApplication>
#include <QLibraryInfo>
#include <QTranslator>

int main(int argc, char** argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    QTranslator translator;
    if (translator.load("qtbase_ru", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app.installTranslator(&translator);
    app.setApplicationName("publisher");
    app.setApplicationDisplayName("Каталог издательства");
    if (!Auth::signIn())
        return 0;
    MainWindow window;
    window.show();
    return app.exec();
}

