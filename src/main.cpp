#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("CPU Load Balancer V3");
    QApplication::setOrganizationName("OS Project");
    MainWindow window;
    window.show();
    return app.exec();
}
