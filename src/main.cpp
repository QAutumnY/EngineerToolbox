#include "MainWindow.h"

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("EngineerToolbox"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("local.engineertoolbox"));
    QCoreApplication::setApplicationName(QStringLiteral("EngineerToolbox"));
    QCoreApplication::setApplicationVersion(QStringLiteral(ENGINEER_TOOLBOX_VERSION));

    application.setStyle(QStringLiteral("Fusion"));
    application.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));
    application.setWindowIcon(QIcon(QStringLiteral(":/icons/app-icon.svg")));

    QFile styleFile(QStringLiteral(":/styles/style.qss"));
    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        application.setStyleSheet(QString::fromUtf8(styleFile.readAll()));
    }

    EngineerToolbox::MainWindow window;
    window.show();
    return application.exec();
}
