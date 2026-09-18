QT       += core gui

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++11

TEMPLATE = app

# 源文件是 UTF-8 编码的，MSVC 不显式指定的话会把中文按本地代码页解释，界面上的中文会变乱码。
msvc: QMAKE_CXXFLAGS += /utf-8

win32: LIBS += -luser32
# 读 exe 的版本信息（GetFileVersionInfoW 那一族）要链 version.dll
win32: LIBS += -lversion
# GetDeviceCaps 在 gdi32 里（main.cpp 用它读屏幕 DPI）
win32: LIBS += -lgdi32

# QueryFullProcessImageNameW 是 Vista 之后才有的 API。MinGW 自带的 windows.h
# 默认按 XP 那个年代裁剪，不显式把目标版本抬上去，这个函数压根不会有声明。
win32: DEFINES += _WIN32_WINNT=0x0600

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    theme.cpp \
    keyboardhook.cpp \
    keyheatwidget.cpp \
    keyboardpage.cpp \
    historypage.cpp \
    apptracker.cpp \
    apptimewidgets.cpp \
    timepage.cpp \
    achievepage.cpp \
    appweeks.cpp

HEADERS += \
    mainwindow.h \
    theme.h \
    keyboardhook.h \
    keyheatwidget.h \
    keyboardpage.h \
    historypage.h \
    apptracker.h \
    apptimewidgets.h \
    timepage.h \
    achievepage.h \
    appweeks.h

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
