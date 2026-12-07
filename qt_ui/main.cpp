#include "mainwindow.h"

#include <QApplication>
#include <mysql/mysql.h>
#include <cstdio>
#include <cstdlib>

int main(int argc, char *argv[])
{
    if (mysql_library_init(0, nullptr, nullptr) != 0) {
        std::fprintf(stderr, "MySQL library init failed\n");
        return EXIT_FAILURE;
    }

    int result;

    {
        QApplication app(argc, argv);

        MainWindow window;
        window.show();

        result = app.exec();

        // 离开作用域，先析构窗口并停止数据库线程
    }

    mysql_library_end();

    return result;
}
