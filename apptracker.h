#ifndef APPTRACKER_H
#define APPTRACKER_H

#include <QDate>
#include <QList>
#include <QMap>
#include <QObject>
#include <QString>
#include <QVector>

class QTimer;

// 一段时间里"程序名 -> 秒数"
typedef QMap<QString, quint64> AppMap;

// 一批天 -> 每天 24 小时的分布。跟键盘那边一样，一次只装一周。
typedef QMap<QDate, QVector<AppMap> > DayHourMap;

// 一天 24 个小时。时间线按小时画，存也按小时存。
enum { kHoursPerDay = 24 };

// 把一天 24 小时的分布汇总成"程序名 -> 秒数"。
// AppTracker 内部就是这么算全天数据的；历史页读旧周的文件时也要这么算一遍。
AppMap sumHours(const QVector<AppMap> &hours);

// 前台程序使用时长统计。
//
// 做法很朴素：每秒看一眼当前前台窗口是哪个程序，给它加一秒。
// 跟键盘钩子不一样，这里不需要系统钩子——GetForegroundWindow() 随时都能问。
//
// 两个坑：
//   1. 光看前台窗口不够。人走了窗口还留在前台，会一直给它加时间，
//      中午吃个饭回来就多出俩小时。所以要配 GetLastInputInfo() 看有没有输入活动，
//      超时就记成"空闲"。
//   2. 时间要按小时分开存。只存全天汇总的话，画不出 24 小时时间线。
//
// 数据跟键盘那份一样按周走：内存只装当前这一周，一周一个文件。
class AppTracker : public QObject
{
    Q_OBJECT

public:
    // storeDir 是"历史数据"文件夹的路径（见 appweeks.h 里的 historyDir）
    explicit AppTracker(const QString &storeDir, QObject *parent = nullptr);

    void start();
    void stop();
    bool isRunning() const { return m_timer != nullptr; }

    // "人不在电脑前"这条记录用的名字
    static QString idleName();

    // ---- 今天 ----
    AppMap  todayApps() const;                  // 程序名 -> 秒数（含空闲）
    AppMap  todayHour(int hour) const;          // 某个小时里的分布
    quint64 todayActive() const;                // 活跃总秒数（不含空闲）
    quint64 todayIdle() const;

    // ---- 当前这一周 ----
    QList<QDate>    days() const;
    AppMap          dayApps(const QDate &d) const;
    QVector<AppMap> dayHours(const QDate &d) const;   // 24 项，画时间线要的
    quint64         dayActive(const QDate &d) const;
    quint64         dayIdle(const QDate &d) const;
    quint64         maxDayActive() const;
    quint64         allActive() const;

    // 存 / 读"当前这一周"的那个文件。存哪儿不用外面操心。
    bool save() const;
    bool load();

    // 某一周的数据文件路径（不一定存在）。历史页翻旧周时拿它去读盘。
    QString weekFilePath(const QDate &anyDayInWeek) const;

    // 从任意一个数据文件里读出一整周，不碰对象自己的状态。
    // 文件打不开或者格式对不上就返回 false，out 会被清空。
    static bool readFile(const QString &path, DayHourMap &out);

private slots:
    void onTick();

private:
    QVector<AppMap> &dayRef(const QDate &d);
    void bump(int hour, const QString &name);
    void dropOtherWeeks();               // 丢掉不属于当前这一周的日子

    // 当前前台窗口是哪个程序。取不到（窗口没句柄、进程开不了）就返回空串。
    QString foregroundApp();

    QString m_dir;                       // "历史数据"文件夹
    QTimer *m_timer;
    QDate   m_today;
    DayHourMap m_days;                   // 只装当前这一周

    // 每秒都要问一次"这是哪个程序"，而读 exe 的版本信息是读文件，不便宜。
    // 缓存一下：同一个 exe 只查一次。
    QMap<QString, QString> m_nameCache;
};

#endif // APPTRACKER_H
