#include "MainWindow.h"
#include "Theme.h"

#include <QApplication>
#include <QString>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    application.setFont(Theme::uiFont());
    application.setStyleSheet(Theme::applicationStyleSheet());
    QApplication::setApplicationName(QStringLiteral("LaTeX Live Editor"));
    QApplication::setOrganizationName(QStringLiteral("LatexLive"));

    MainWindow window;
    window.resize(1440, 900);
    window.show();

    if (argc > 1) {
        window.loadFile(QString::fromLocal8Bit(argv[1]));
    }

    return application.exec();
}
