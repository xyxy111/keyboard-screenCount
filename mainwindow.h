#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QDate>
#include <QMainWindow>
#include <QSize>
#include <QVector>

class KeyboardHook;
class AppTracker;
class KeyboardPage;
class HistoryPage;
class TimePage;
class YearPage;
class QStackedWidget;
class QPushButton;
class QCheckBox;
class QLabel;
class QGridLayout;
class QHBoxLayout;
class QFrame;
class QTimer;
class QVBoxLayout;
class ThemePicker;   // 定义在 mainwindow.cpp 里，就是右上角那排配色圆点

// 主窗口。本身不画任何数据，只负责三件事：
//   1. 管着底下所有数据模块（键盘钩子 + 前台程序时长）
//   2. 顶上那排切换按钮 + 一个 QStackedWidget，切换各个界面
//   3. 换配色：把界面上那些"颜色写在样式表里"的控件重设一遍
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
    void onYearDayClicked(const QDate &d);   // 年度页点了某一天 -> 跳历史页

private:
    void buildUi();
    void showPage(int index);     // 切到第 index 页（顶栏按钮和跳转都走这儿）
    bool saveToDisk();
    void setMini(bool on);        // 缩小 / 恢复
    void updateMini();            // 把键盘页那几个数字填进小面板
    void applyTheme(int index);   // 换一套配色：存配置 + 重设样式 + 重画

    KeyboardHook    *m_hook;
    AppTracker      *m_tracker;

    // 四个页面 + 顶上那排切换按钮。没用 QTabWidget：它的标签是"子控件"，
    // 样式表里给 QTabBar::tab 设 font-size 的时候，算标签宽度用的是控件字体、
    // 画字用的是样式表字体，两边对不上，字会被裁掉一截（"键盘热力图"只剩"盘热力"）。
    // 换成四个普通按钮就正常了——按钮是真正的控件，样式表里的字号会被应用到
    // 控件字体上，算宽度和画字用的是同一个。
    QStackedWidget  *m_stack;
    QVector<QPushButton *> m_nav;
    KeyboardPage    *m_pageKeyboard;
    TimePage        *m_pageTime;
    HistoryPage     *m_pageHistory;
    YearPage        *m_pageYear;    // 界面四：年度贡献图。它的数据在磁盘上，切过去才读
    QWidget         *m_central;     // 中央控件，窗口底色画在它身上

    // ---- 缩小模式 ----
    // 整排顶栏（切页药丸 + 置顶 + 配色 + 缩小按钮）收起来，换成一个小面板：
    // 几行"标题 + 数值"竖着排，底下一条"放大"。
    // 早先版本是收成一条和窗口一样宽的窄条，横在屏幕顶上会压住别人窗口的
    // 标题栏按钮，所以改成这么个小方块。
    QWidget         *m_topBar;      // 顶栏整行，缩小时整块藏掉
    QPushButton     *m_btnMini;     // 顶栏右边的"缩小"
    QWidget         *m_miniBar;     // 缩小后那个小面板
    QFrame          *m_miniHero;    // 面板顶上那张高亮卡片（"今天"）
    QGridLayout     *m_miniGrid;    // 面板里那三行的网格，算宽度要用
    QHBoxLayout     *m_miniHeroRow; // 上面那张卡片里的一行，算宽度也要用
    QLabel          *m_miniKey[4];  // 面板左边的灰色小标题
    QLabel          *m_miniVal[4];  // 面板右边对应的数值
    QPushButton     *m_btnRestore;  // 面板底部的"放大"
    QVBoxLayout     *m_rootLayout;  // 中央控件的根布局，缩小时要问它尺寸
    bool             m_mini;
    QSize            m_fullSize;    // 进缩小模式前的窗口尺寸，恢复时用
    bool             m_fullMaxed;   // 进缩小模式前是不是最大化的

    QCheckBox       *m_chkTop;
    ThemePicker     *m_themePicker; // 右上角那排配色圆点
    QTimer          *m_timer;
    QTimer          *m_saveTimer;

    // 上次落盘时的累计数，没变就不用重复写。两个模块各记一个。
    quint64          m_lastSavedKeys;
    quint64          m_lastSavedApps;
};

#endif // MAINWINDOW_H
