#include "MainWindow.h"
#include <QApplication>
int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("QQ说说管理器");
    QApplication::setOrganizationName("LocalTools");
    QApplication::setQuitOnLastWindowClosed(false);
    MainWindow w;
    w.show();
    return app.exec();
}
