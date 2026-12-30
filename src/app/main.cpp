#include "app/VideoOutput.h"
#include "ui/PlayerWindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QLibraryInfo>
#include <QTranslator>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    configureVideoOutput();
    app.setOrganizationName("varnamala");
    app.setApplicationName("Varṇamālā");
    QTranslator qt;
    qt.load("qtbase_de", QLibraryInfo::location(QLibraryInfo::TranslationsPath));
    app.installTranslator(&qt);
    QCommandLineParser parser;
    parser.setApplicationDescription("Varṇamālā · Devanāgarī schreiben lernen");
    parser.addHelpOption();
    parser.addPositionalArgument("Datei", "JSON-Zuordnung oder lokales Video", "[Datei]");
    parser.process(app);
    if (parser.positionalArguments().size() > 1)
        parser.showHelp(2);

    PlayerWindow window;
    window.show();
    const auto file = parser.positionalArguments().value(0);
    if (file.isEmpty())
        window.restoreLastFile();
    else if (file.endsWith(".json", Qt::CaseInsensitive))
        window.openMapping(file);
    else
        window.openFile(file);
    return app.exec();
}
