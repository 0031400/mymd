#include <QApplication>
#include <QFileInfo>
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("QtTextEditor");

    MainWindow window;
    if (argc > 1) {
        const QString filePath = QString::fromLocal8Bit(argv[1]);
        if (QFileInfo::exists(filePath)) {
            window.openFilePath(filePath);
        }
    }
    window.show();

    return app.exec();
}