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

    // ---- 当前这一周 ----
    QList<QDate> days() const;
    DayCounts    dayCounts(const QDate &d) const;
    quint64      dayTotal(const QDate &d) const;
    quint64      maxDayTotal() const;
    quint64      allTotal() const;

    // 存 / 读"当前这一周"的那个文件。存哪儿不用外面操心。
    bool save() const;
    bool load();

    // 某一周的数据文件路径（不一定存在）。历史页翻旧周时拿它去读盘。
    QString weekFilePath(const QDate &anyDayInWeek) const;

    // 从任意一个数据文件里读出一整周，不碰对象自己的状态。
    // 文件打不开或者格式对不上就返回 false，out 会被清空。
    static bool readFile(const QString &path, DayCountMap &out);

private:
    static LRESULT CALLBACK hookProc(int nCode, WPARAM wParam, LPARAM lParam);
    void record(int vk);
    void bump(int vk);                   // 往"今天"那张表上加一笔
    void dropOtherWeeks();               // 丢掉不属于当前这一周的日子
    DayCounts &dayRef(const QDate &d);

    static KeyboardHook *s_self;

    QString     m_dir;                   // "历史数据"文件夹
    HHOOK       m_hook;                  // 键盘钩子
    QDate       m_today;                 // 缓存"今天"，程序跨午夜时自动翻页
    DayCountMap m_days;                  // 只装当前这一周
    DWORD       m_lastVk;                // 下面这两个配合，用来过滤长按产生的重复
    DWORD       m_lastTick;
};

// 虚拟键码 -> 人类看得懂的名字（0x41 -> "A"）
QString idxName(int vk);

#endif // KEYBOARDHOOK_H
