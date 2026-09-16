#include "mainwindow.h"

#include <QApplication>
#include <QByteArray>
#include <QtGlobal>

#ifdef Q_OS_WIN
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

// 读出这台机器的屏幕缩放比（96 DPI 就是 100%，144 DPI 就是 150%）。
//
// 为什么要自己读：Qt 5.12 在 Windows 上会把屏幕缩放比**四舍五入成整数**，
// 150% 被它算成 200%。后果是 Qt 以为整块屏幕只有 1280x720 逻辑像素，
// 界面整体放大 2 倍（该 1.5 倍的），窗口还会被系统裁进屏幕里——
// 我请求 860 高，实际只给到 705，底下那截内容就顶出窗口了。
// 所以这里把真实的小数比读出来，直接喂给 Qt，绕开它那套取整。
static double screenScale()
{
#ifdef Q_OS_WIN
    // 不先声明"本进程自己处理 DPI"，GetDeviceCaps 一律按 96 返回，
    // 读出来的缩放比永远是 1。必须先声明。已经声明过的话这句是空操作。
    SetProcessDPIAware();

    HDC hdc = GetDC(0);
    const int dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc)
        ReleaseDC(0, hdc);

    return dpi > 0 ? double(dpi) / 96.0 : 1.0;
#else
    return 1.0;
#endif
}

int main(int argc, char *argv[])
{
    // 高分屏上（比如 2560x1440 开 150% 缩放）必须开这个。不开的话 Windows 会把
    // 整个窗口当位图放大 1.5 倍：字发虚、发小，界面元素全是糊的。
    //
    // 开了之后 Qt 才知道真实的缩放比，窗口和字体都按逻辑像素走，再由 Qt 自己
    // 按设备像素比去渲染——字是清楚的。
    //
    // 这两句必须在 QApplication 构造之前调，构造完再设就没用了。
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling, true);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps, true);

    // 上面那个"Qt 5.12 把缩放比取整"的坑，得在 QApplication 构造之前绕开，
    // 所以这两句也得在这儿，不能挪到 main 后面去。
    //
    // QT_AUTO_SCREEN_SCALE_FACTOR=0：别让 Qt 按屏幕自己算（它一算就取整）。
    // QT_SCALE_FACTOR：改成我们自己读出来的小数比。这个值是直接用的，不取整。
    // 用户要是在外面自己设过 QT_SCALE_FACTOR，那就听用户的，我们不动。
    if (!qEnvironmentVariableIsSet("QT_SCALE_FACTOR"))
    {
        qputenv("QT_AUTO_SCREEN_SCALE_FACTOR", "0");
        qputenv("QT_SCALE_FACTOR", QByteArray::number(screenScale(), 'f', 2));
    }

    QApplication a(argc, argv);
    MainWindow w;
    w.show();
    return a.exec();
}
