#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSize>
#include <QVector>

class KeyboardHook;
class AppTracker;
class KeyboardPage;
class HistoryPage;
class TimePage;
class QStackedWidget;
class QPushButton;
class QCheckBox;
class QLabel;
class QTimer;
class QVBoxLayout;

// 主窗口。本身不画任何数据，只负责两件事：
//   1. 管着底下所有数据模块（键盘钩子 + 前台程序时长）
//   2. 顶上那排切换按钮 + 一个 QStackedWidget，切换各个界面
//
// 记录是常开的，界面上没有开始/暂停/清空/存盘这些按钮——那些都是自动做的。
// 关掉窗口就是退出程序。早先版本会收进系统托盘接着在后台统计，但从 IDE 里
// 启动的时候那个进程一直挂着不走、还强杀不掉（强杀不走 closeEvent，不存盘），
// 太别扭，就去掉了。
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onNavClicked(int index);
    void onTick();
    void onAutoSave();
    void onTopMostToggled(bool on);
    void onMiniToggled(bool on);
    void onRestoreClicked();

private:
    void buildUi();
    bool saveToDisk();
    void setMini(bool on);      // 缩小 / 恢复。两个按钮和双击都走它

    KeyboardHook    *m_hook;
    AppTracker      *m_tracker;

    // 三个页面 + 顶上那排切换按钮。没用 QTabWidget：它的标签是"子控件"，
    // 样式表里给 QTabBar::tab 设 font-size 的时候，算标签宽度用的是控件字体、
    // 画字用的是样式表字体，两边对不上，字会被裁掉一截（"键盘热力图"只剩"盘热力"）。
    // 换成三个普通按钮就正常了——按钮是真正的控件，样式表里的字号会被应用到
    // 控件字体上，算宽度和画字用的是同一个。
    QStackedWidget  *m_stack;
    QVector<QPushButton *> m_nav;
    KeyboardPage    *m_pageKeyboard;
    TimePage        *m_pageTime;
    HistoryPage     *m_pageHistory;

    // ---- 缩小模式 ----
    // 整排顶栏（切页药丸 + 置顶 + 缩小按钮）收起来，只留一条窄条：
    // 键盘那行统计 + 一个"放大"按钮。窗口高度跟着收成一条。
    QWidget         *m_topBar;      // 顶栏整行，缩小时整块藏掉
    QPushButton     *m_btnMini;     // 顶栏右边的"缩小"
    QWidget         *m_miniBar;     // 缩小后那条窄条
    QLabel          *m_miniLabel;   // 窄条上的统计文字
    QPushButton     *m_btnRestore;  // 窄条右边的"放大"
    QVBoxLayout     *m_rootLayout;  // 中央控件的根布局，缩小时要问它边距
    bool             m_mini;
    QSize            m_fullSize;    // 进缩小模式前的窗口尺寸，恢复时用
    bool             m_fullMaxed;   // 进缩小模式前是不是最大化的

    QCheckBox       *m_chkTop;
    QTimer          *m_timer;
    QTimer          *m_saveTimer;

    // 上次落盘时的累计数，没变就不用重复写。两个模块各记一个。
    quint64          m_lastSavedKeys;
    quint64          m_lastSavedApps;
};

#endif // MAINWINDOW_H
