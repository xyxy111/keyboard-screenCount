#ifndef KEYBOARDPAGE_H
#define KEYBOARDPAGE_H

#include <QWidget>
#include <QElapsedTimer>
#include <QString>

class KeyboardHook;
class KeyHeatWidget;
class QLabel;

// 键盘页那几个数字。
//
// 热力图底下那一行文字、主窗口缩小后的小面板，都从这一份取——refresh() 里算一次，
// 两个地方各按自己的样子排版。分开算两遍的话，哪天改了一边忘了另一边就对不上了。
struct KeyStats
{
    quint64 today     = 0;    // 今天按了多少次
    quint64 week      = 0;    // 本周一共多少次
    int     weekDays  = 0;    // 本周记了几天
    quint64 session   = 0;    // 本次运行（从打开程序算起）按了多少次
    QString sessionDur;       // 本次运行了多久，mm:ss
    int     perMinute = 0;    // 本次运行平均每分钟多少次
    QString hotKey;           // 今天按得最多的那个键，没记录就是 "—"
    quint64 hotCount  = 0;
};

// 界面一：键盘热力图。
// 上面是 104 键的自绘热力图，下面一行是今天 / 累计 / 本次运行的统计。
class KeyboardPage : public QWidget
{
    Q_OBJECT

public:
    explicit KeyboardPage(KeyboardHook *hook, QWidget *parent = nullptr);

    void refresh();          // 定时器叫的，重画热力图 + 更新统计

    // 换配色之后由主窗口叫一下。热力图不用管（它画的时候直接问 theme()），
    // 只有下面那行统计的字色是写在样式表里的，得重设。
    void applyTheme();

    // 下面那行统计的原文（一整行）。主窗口缩小后的小面板不直接用这行，
    // 但它和 stats() 是同一份数据。
    QString statsText() const;

    // 同一份数字，按项给出来，方便小面板竖着排几行
    KeyStats stats() const { return m_num; }

private:
    KeyboardHook  *m_hook;
    KeyHeatWidget *m_heat;
    QLabel        *m_stats;
    QLabel        *m_combos;    // 底下第二行：今天按得最多的几个组合键
    KeyStats       m_num;       // refresh() 算好的那几个数

    QElapsedTimer  m_clock;
    quint64        m_baseAll;   // 页面建好那一刻的累计数，用来算"本次运行"的增量
};

#endif // KEYBOARDPAGE_H
