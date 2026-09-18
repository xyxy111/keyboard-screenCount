#ifndef KEYBOARDHOOK_H
#define KEYBOARDHOOK_H

// MinGW 的 os_defines.h 里已经定义过这两个宏，重复定义会有警告，所以包一层
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <QDate>
#include <QList>
#include <QMap>
#include <QObject>
#include <QString>
#include <QVector>

// 一天的计数表，下标就是虚拟键码（VK 只到 0xFE，256 个够用）
enum
{
    kKeyCount  = 256,
    kCountSize = 256
};

typedef QVector<quint64> DayCounts;

// 一批天 -> 每天的计数。这个程序一次只装一周，所以它装的就是"一周的数据"。
typedef QMap<QDate, DayCounts> DayCountMap;

// ---------------- 组合键（快捷键） ----------------
//
// 光记"哪个键按了多少次"看不出习惯——Ctrl 按了八万次，可它是配着 C 用的还是配着 V
// 用的，差得远。所以按下某个键的时候，顺便看一眼这会儿还按着哪几个修饰键，
// 拼成一个"组合"再记一笔。
//
// 组合键编码成一个 quint32：低 8 位是主键的虚拟键码，高 8 位是修饰键的位。
// 不存字符串，是因为这个编码是在**钩子回调里**算的——回调里绝对不能做重活，
// 拼字符串、查键名（GetKeyNameTextA）这种都要挪到显示的时候再做。
enum
{
    kModCtrl  = 1,
    kModShift = 2,
    kModAlt   = 4,
    kModWin   = 8
};

// 一天里每个组合键各按了多少次
typedef QMap<quint32, quint64> DayCombos;

// 一批天 -> 每天的组合键计数
typedef QMap<QDate, DayCombos> DayComboMap;

// 全局键盘钩子。
//
// 用 WH_KEYBOARD_LL 挂在系统层面的低级钩子，不管焦点在哪个程序里都能收到，
// 所以切到别的窗口敲键盘也能统计到。
//
// 数据按周走：内存里只装当前这一周。跨周的时候把手上这一周写进"历史数据"
// 文件夹里它自己的文件，再换上新的一周。想翻旧周就去磁盘上读那个文件
// （历史页就是这么干的），不用把几十天全揣在内存里。
class KeyboardHook : public QObject
{
    Q_OBJECT

public:
    // storeDir 是"历史数据"文件夹的路径（见 appweeks.h 里的 historyDir）
    explicit KeyboardHook(const QString &storeDir, QObject *parent = nullptr);
    ~KeyboardHook();

    bool start();
    void stop();
    bool isRunning() const { return m_hook != nullptr; }

    // ---- 今天 ----
    quint64 todayCount(int vk) const;
    quint64 todayTotal() const;
    quint64 todayMax() const;            // 按得最多的那个键，用来做热力归一化

    // ---- 今天的组合键 ----
    // 按次数从多到少排好，最多给 n 条。没人按过组合键就返回空的。
    QList<QPair<quint32, quint64> > todayTopCombos(int n) const;

    // ---- 当前这一周 ----
    QList<QDate> days() const;
    DayCounts    dayCounts(const QDate &d) const;
    quint64      dayTotal(const QDate &d) const;
    quint64      maxDayTotal() const;
    quint64      allTotal() const;

    // 存 / 读"当前这一周"的那个文件。存哪儿不用外面操心。
    // 键盘计数和组合键是**两个文件**，分别叫 keyheat-… 和 combo-…。
    // 分开存是有意的：组合键是后加的功能，要是塞进 keyheat 那个格式里，
    // 就得改版本号，而版本号一对不上老代码就直接不认了——用户攒的历史数据
    // 会一下子全读不出来。宁可多一个文件。
    bool save() const;
    bool load();

    // 某一周的数据文件路径（不一定存在）。历史页翻旧周时拿它去读盘。
    QString weekFilePath(const QDate &anyDayInWeek) const;

    // 从任意一个数据文件里读出一整周，不碰对象自己的状态。
    // 文件打不开或者格式对不上就返回 false，out 会被清空。
    static bool readFile(const QString &path, DayCountMap &out);

    // 组合键那一份的路径 / 读法，跟上面两个是平行的
    QString comboFilePath(const QDate &anyDayInWeek) const;
    static bool readComboFile(const QString &path, DayComboMap &out);

private:
    static LRESULT CALLBACK hookProc(int nCode, WPARAM wParam, LPARAM lParam);
    void record(int vk);
    void bump(int vk);                   // 往"今天"那张表上加一笔
    void bumpCombo(quint32 code);        // 往"今天"的组合键表上加一笔
    void ensureToday();                  // 确认没跨午夜/跨周，跨了就把上一周归档
    void dropOtherWeeks();               // 丢掉不属于当前这一周的日子
    DayCounts &dayRef(const QDate &d);
    DayCombos &comboRef(const QDate &d);

    bool saveKeys() const;
    bool saveCombos() const;

    static KeyboardHook *s_self;

    QString     m_dir;                   // "历史数据"文件夹
    HHOOK       m_hook;                  // 键盘钩子
    QDate       m_today;                 // 缓存"今天"，程序跨午夜时自动翻页
    DayCountMap m_days;                  // 只装当前这一周
    DayComboMap m_combos;                // 同上，组合键那一份
    DWORD       m_lastVk;                // 下面这两个配合，用来过滤长按产生的重复
    DWORD       m_lastTick;
};

// 虚拟键码 -> 人类看得懂的名字（0x41 -> "A"）
QString idxName(int vk);

// 组合键编码 -> 给人看的样子（"Ctrl+Shift+S"）。
// 只在显示 / 存盘之外的地方叫，别在钩子回调里叫。
QString comboName(quint32 code);

#endif // KEYBOARDHOOK_H
