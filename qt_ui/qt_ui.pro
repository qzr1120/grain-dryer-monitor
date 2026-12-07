QT       += core gui

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    dbworker.cpp \
    main.cpp \
    mainwindow.cpp\
    $$PWD/../src/db_mysql.c \# 复用现有 C 数据库模块
    tcpworker.cpp\
    $$PWD/../src/tcp_send.c\
    $$PWD/../src/rs485_recv.c

HEADERS += \
    dbworker.h \
    mainwindow.h \
    tcpworker.h

FORMS += \
    mainwindow.ui

INCLUDEPATH += $$PWD/../inc
RESOURCES += $$PWD/dryer_art/dryer.qrc

# MySQL 头文件和链接参数
QMAKE_CFLAGS += $$system(mysql_config --cflags)
QMAKE_CXXFLAGS += $$system(mysql_config --cflags)
LIBS += $$system(mysql_config --libs)

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
