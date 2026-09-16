#include "apptracker.h"
#include "appweeks.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winver.h>

#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QTime>
#include <QTimer>

// 多久没有键鼠输入就认为"人不在电脑前"。三分钟是个比较舒服的值：
// 看一集短视频不会被打成空闲，出门吃饭一定会。
static const DWORD kIdleMs = 3 * 60 * 1000;

// 采样间隔。一秒一次足够了，一天也就 86400 次，而且每次只是加一。
static const int kSampleMs = 1000;

// 文件头，跟键盘那份数据文件一个套路
static const quint32 kFileMagic   = 0x4150544D;   // 'APTM'
static const quint32 kFileVersion = 1;

QString AppTracker::idleName()
{
    return QStringLiteral("空闲");
}

AppTracker::AppTracker(const QString &storeDir, QObject *parent)
    : QObject(parent)
    , m_dir(storeDir)
    , m_timer(nullptr)
    , m_today(QDate::currentDate())
{
    dayRef(m_today);   // 保证"今天"这条记录一定在
}

void AppTracker::start()
{
    if (m_timer)
        return;

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &AppTracker::onTick);
    m_timer->start(kSampleMs);
}

void AppTracker::stop()
{
    if (!m_timer)
        return;

    m_timer->stop();
    delete m_timer;
    m_timer = nullptr;
}

// ---------------- 采样 ----------------

// 问系统"距离上一次键盘或鼠标输入过了多久"
static bool isIdleNow()
{
    LASTINPUTINFO lii;
    lii.cbSize = sizeof(LASTINPUTINFO);
    if (!GetLastInputInfo(&lii))
        return false;

    // GetTickCount 和 dwTime 都是 DWORD，直接相减。就算系统开了 49 天
    // 导致 GetTickCount 回绕，无符号减法的结果也还是对的。
    const DWORD idle = GetTickCount() - lii.dwTime;
    return idle >= kIdleMs;
}

// 把 exe 的版本信息里那句"文件说明"抠出来，比文件名好看得多。
// 取不到就退回文件名（去掉扩展名）。
static QString friendlyName(const QString &exePath)
{
    const QString fallback = QFileInfo(exePath).completeBaseName();

    const wchar_t *path = reinterpret_cast<const wchar_t *>(exePath.utf16());

    DWORD dummy = 0;
    const DWORD size = GetFileVersionInfoSizeW(path, &dummy);
    if (size == 0)
        return fallback;

    QByteArray buf(int(size), 0);
    if (!GetFileVersionInfoW(path, 0, size, buf.data()))
        return fallback;

    // 版本信息里每种语言一份，取第一份就行
    struct LangAndCp { WORD lang; WORD cp; };
    LangAndCp *tr = nullptr;
    UINT cbTr = 0;
    if (!VerQueryValueW(buf.constData(), L"\\VarFileInfo\\Translation",
                        reinterpret_cast<LPVOID *>(&tr), &cbTr)
        || cbTr < sizeof(LangAndCp))
    {
        return fallback;
    }

    const QString sub = QString("\\StringFileInfo\\%1%2\\FileDescription")
                        .arg(int(tr[0].lang), 4, 16, QChar('0'))
                        .arg(int(tr[0].cp),   4, 16, QChar('0'));

    wchar_t *desc = nullptr;
    UINT len = 0;
    if (VerQueryValueW(buf.constData(), reinterpret_cast<LPCWSTR>(sub.utf16()),
                       reinterpret_cast<LPVOID *>(&desc), &len)
        && len > 1)
    {
        return QString::fromWCharArray(desc, int(len - 1));
    }

    return fallback;
}

// 当前前台窗口属于哪个程序
QString AppTracker::foregroundApp()
{
    HWND hwnd = GetForegroundWindow();
    if (!hwnd)
        return QString();

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0)
        return QString();

    // 只问"这个进程的映像是谁"，不需要读写它的内存，权限要得越少越好
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h)
        return QString();

    wchar_t path[MAX_PATH] = { 0 };
    DWORD len = MAX_PATH;
    QString full;
    if (QueryFullProcessImageNameW(h, 0, path, &len))
        full = QString::fromWCharArray(path, int(len));
    CloseHandle(h);

    if (full.isEmpty())
        return QString();

    QMap<QString, QString>::const_iterator it = m_nameCache.constFind(full);
    if (it != m_nameCache.constEnd())
        return it.value();

    const QString name = friendlyName(full);
    m_nameCache.insert(full, name);
    return name;
}

void AppTracker::onTick()
{
    // 程序可能一直开着跨了午夜，所以每次都确认一下"今天"还是不是那个今天
    const QDate nowDate = QDate::currentDate();
    if (nowDate != m_today)
    {
        if (weekStart(nowDate) != weekStart(m_today))
        {
            // 跨周了。这会儿 m_today 还停在上一周，所以这次 save 正好落到
            // 上一周的文件里，等于顺手把上一周归档。
            save();
            m_days.clear();
        }
        else
        {
            dropOtherWeeks();
        }

        m_today = nowDate;
        load();              // 新的一周可能已经有存档
        dayRef(m_today);
    }

    const int hour = QTime::currentTime().hour();

    if (isIdleNow())
    {
        bump(hour, idleName());
        return;
    }

    const QString app = foregroundApp();
    if (!app.isEmpty())
        bump(hour, app);
}

void AppTracker::dropOtherWeeks()
{
    const QDate ws = weekStart(QDate::currentDate());
    const QDate we = ws.addDays(6);

    // 先收集再删。一边遍历一边改容器是自找麻烦。
    QList<QDate> old;
    for (DayHourMap::const_iterator it = m_days.constBegin(); it != m_days.constEnd(); ++it)
    {
        if (it.key() < ws || it.key() > we)
            old.append(it.key());
    }
    for (int i = 0; i < old.size(); ++i)
        m_days.remove(old.at(i));
}

void AppTracker::bump(int hour, const QString &name)
{
    if (name.isEmpty() || hour < 0 || hour >= kHoursPerDay)
        return;

    dayRef(m_today)[hour][name]++;
}

QVector<AppMap> &AppTracker::dayRef(const QDate &d)
{
    DayHourMap::iterator it = m_days.find(d);
    if (it == m_days.end())
        it = m_days.insert(d, QVector<AppMap>(kHoursPerDay));
    return it.value();
}

// ---------------- 查询 ----------------

AppMap AppTracker::dayApps(const QDate &d) const
{
    DayHourMap::const_iterator it = m_days.constFind(d);
    if (it == m_days.constEnd())
        return AppMap();

    // 全天汇总就是把 24 个小时加起来。不单独存一份，省得两边对不上。
    return sumHours(it.value());
}

AppMap sumHours(const QVector<AppMap> &hours)
{
    AppMap sum;
    for (int h = 0; h < hours.size(); ++h)
    {
        const AppMap &m = hours.at(h);
        for (AppMap::const_iterator a = m.constBegin(); a != m.constEnd(); ++a)
            sum[a.key()] += a.value();
    }
    return sum;
}

AppMap AppTracker::todayApps() const
{
    return dayApps(m_today);
}

AppMap AppTracker::todayHour(int hour) const
{
    DayHourMap::const_iterator it = m_days.constFind(m_today);
    if (it == m_days.constEnd() || hour < 0 || hour >= it.value().size())
        return AppMap();
    return it.value().at(hour);
}

QVector<AppMap> AppTracker::dayHours(const QDate &d) const
{
    DayHourMap::const_iterator it = m_days.constFind(d);
    if (it == m_days.constEnd())
        return QVector<AppMap>(kHoursPerDay);
    return it.value();
}

quint64 AppTracker::dayActive(const QDate &d) const
{
    const AppMap all = dayApps(d);
    quint64 s = 0;
    for (AppMap::const_iterator a = all.constBegin(); a != all.constEnd(); ++a)
    {
        if (a.key() != idleName())
            s += a.value();
    }
    return s;
}

quint64 AppTracker::todayActive() const
{
    return dayActive(m_today);
}

quint64 AppTracker::dayIdle(const QDate &d) const
{
    const AppMap all = dayApps(d);
    AppMap::const_iterator it = all.constFind(idleName());
    return (it == all.constEnd()) ? 0 : it.value();
}

quint64 AppTracker::todayIdle() const
{
    return dayIdle(m_today);
}

QList<QDate> AppTracker::days() const
{
    return m_days.keys();
}

quint64 AppTracker::maxDayActive() const
{
    quint64 m = 0;
    for (DayHourMap::const_iterator it = m_days.constBegin(); it != m_days.constEnd(); ++it)
    {
        const quint64 s = dayActive(it.key());
        if (s > m)
            m = s;
    }
    return m;
}

quint64 AppTracker::allActive() const
{
    quint64 s = 0;
    for (DayHourMap::const_iterator it = m_days.constBegin(); it != m_days.constEnd(); ++it)
    {
        s += dayActive(it.key());
    }
    return s;
}

// ---------------- 存盘 ----------------

QString AppTracker::weekFilePath(const QDate &anyDayInWeek) const
{
    return m_dir + "/apptime-" + weekTag(anyDayInWeek) + ".dat";
}

bool AppTracker::save() const
{
    // 用 m_today 而不是 currentDate()：程序跨了午夜还没人动过电脑的话，
    // m_today 会停在昨天，而 m_days 里装的正好是昨天那一周的数据。
    QFile f(weekFilePath(m_today));
    if (!f.open(QIODevice::WriteOnly))
        return false;

    QDataStream ds(&f);
    ds.setVersion(QDataStream::Qt_5_12);

    ds << kFileMagic;
    ds << kFileVersion;
    ds << quint32(m_days.size());

    for (DayHourMap::const_iterator it = m_days.constBegin(); it != m_days.constEnd(); ++it)
    {
        ds << it.key().toString(Qt::ISODate);

        const QVector<AppMap> &hours = it.value();
        for (int h = 0; h < kHoursPerDay; ++h)
        {
            const AppMap m = (h < hours.size()) ? hours.at(h) : AppMap();
            ds << quint32(m.size());
            for (AppMap::const_iterator a = m.constBegin(); a != m.constEnd(); ++a)
                ds << a.key() << a.value();
        }
    }

    f.close();
    return true;
}

bool AppTracker::load()
{
    DayHourMap days;
    if (!readFile(weekFilePath(QDate::currentDate()), days))
        return false;

    m_days  = days;
    m_today = QDate::currentDate();
    dropOtherWeeks();
    dayRef(m_today);
    return true;
}

bool AppTracker::readFile(const QString &path, DayHourMap &out)
{
    out.clear();

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;

    QDataStream ds(&f);
    ds.setVersion(QDataStream::Qt_5_12);

    quint32 magic = 0;
    quint32 ver   = 0;
    quint32 n     = 0;
    ds >> magic >> ver >> n;

    if (magic != kFileMagic || ver != kFileVersion)
        return false;

    DayHourMap tmp;
    for (quint32 i = 0; i < n; ++i)
    {
        QString s;
        ds >> s;

        QVector<AppMap> hours(kHoursPerDay);
        for (int h = 0; h < kHoursPerDay; ++h)
        {
            quint32 cnt = 0;
            ds >> cnt;
            for (quint32 k = 0; k < cnt; ++k)
            {
                QString name;
                quint64 secs = 0;
                ds >> name >> secs;
                hours[h][name] = secs;
            }
        }

        const QDate d = QDate::fromString(s, Qt::ISODate);
        if (d.isValid())
            tmp.insert(d, hours);
    }
    f.close();

    if (ds.status() != QDataStream::Ok)
        return false;

    out = tmp;
    return true;
}
