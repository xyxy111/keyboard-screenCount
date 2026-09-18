#include "keyboardhook.h"
#include "appweeks.h"

#include <QFile>
#include <QDataStream>

// 数据文件开头放这两个东西用来认格式。以后要是再改存储结构，
// 把 kFileVersion 加一，读到对不上的版本就直接忽略，不至于硬解析出一堆垃圾。
// v2 = 一天 256 项键盘计数。
static const quint32 kFileMagic   = 0x4B485354;   // 'KHST'
static const quint32 kFileVersion = 2;

KeyboardHook *KeyboardHook::s_self = nullptr;

KeyboardHook::KeyboardHook(const QString &storeDir, QObject *parent)
    : QObject(parent)
    , m_dir(storeDir)
    , m_hook(nullptr)
    , m_today(QDate::currentDate())
    , m_lastVk(0)
    , m_lastTick(0)
{
    dayRef(m_today);   // 保证"今天"这条记录一定存在，后面查的时候不用到处判空
}

KeyboardHook::~KeyboardHook()
{
    stop();
}

bool KeyboardHook::start()
{
    if (m_hook)
        return true;

    s_self = this;

    // 低级钩子：回调由安装钩子的这个线程（也就是 Qt 主线程）的消息循环驱动，
    // 所以不需要单独的线程。回调里绝对不能做重活，否则系统会认为钩子卡死并把它摘掉。
    m_hook = SetWindowsHookExA(WH_KEYBOARD_LL, &KeyboardHook::hookProc,
                               GetModuleHandleA(nullptr), 0);
    if (!m_hook)
    {
        s_self = nullptr;
        return false;
    }
    return true;
}

void KeyboardHook::stop()
{
    if (m_hook)
    {
        UnhookWindowsHookEx(m_hook);
        m_hook = nullptr;
    }
    if (s_self == this)
        s_self = nullptr;
}

LRESULT CALLBACK KeyboardHook::hookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    // nCode < 0 时不能处理，必须原样传下去
    if (nCode == HC_ACTION && s_self)
    {
        // 只认按下，不认抬起，不然次数会翻倍
        if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)
        {
            const KBDLLHOOKSTRUCT *kb = reinterpret_cast<const KBDLLHOOKSTRUCT *>(lParam);
            s_self->record(static_cast<int>(kb->vkCode));
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

void KeyboardHook::record(int vk)
{
    // 按住不放的时候，系统会每隔几十毫秒重复发一次 KEYDOWN。
    // 这里用一个很短的时间窗把这种重复滤掉，否则统计出来的次数会虚高好几倍。
    const DWORD now = GetTickCount();
    if (vk == static_cast<int>(m_lastVk) && (now - m_lastTick) < 40)
    {
        m_lastTick = now;
        return;
    }
    m_lastVk = static_cast<DWORD>(vk);
    m_lastTick = now;

    if (vk < 0 || vk >= kKeyCount)
        return;

    bump(vk);
}

void KeyboardHook::bump(int vk)
{
    if (vk < 0 || vk >= kCountSize)
        return;

    // 程序可能一直开着跨了午夜，所以每记一笔都确认一下"今天"还是不是那个今天。
    // QDate::currentDate() 就是读一次系统时间，比一次键盘中断本身还便宜，放这儿没问题。
    const QDate nowDate = QDate::currentDate();
    if (nowDate != m_today)
    {
        if (weekStart(nowDate) != weekStart(m_today))
        {
            // 跨周了。这会儿 m_today 还停在上一周，所以这次 save 正好落到
            // 上一周的文件里，等于顺手把上一周归档。平时每 60 秒也会自动存一次，
            // 所以就算这一步失败了，上一周的数据也早就在盘上了。
            save();
            m_days.clear();
        }
        else
        {
            dropOtherWeeks();
        }

        m_today = nowDate;
        load();              // 新的一周可能已经有存档（比如今天早些时候跑过一次）
        dayRef(m_today);
    }

    dayRef(m_today)[vk]++;
}

void KeyboardHook::dropOtherWeeks()
{
    const QDate ws = weekStart(QDate::currentDate());
    const QDate we = ws.addDays(6);

    // 先收集再删。一边遍历一边改容器是自找麻烦。
    QList<QDate> old;
    for (DayCountMap::const_iterator it = m_days.constBegin(); it != m_days.constEnd(); ++it)
    {
        if (it.key() < ws || it.key() > we)
            old.append(it.key());
    }
    for (int i = 0; i < old.size(); ++i)
        m_days.remove(old.at(i));
}

DayCounts &KeyboardHook::dayRef(const QDate &d)
{
    DayCountMap::iterator it = m_days.find(d);
    if (it == m_days.end())
        it = m_days.insert(d, DayCounts(kCountSize, 0));
    return it.value();
}

quint64 KeyboardHook::todayCount(int idx) const
{
    if (idx < 0 || idx >= kCountSize)
        return 0;

    DayCountMap::const_iterator it = m_days.constFind(m_today);
    if (it == m_days.constEnd() || idx >= it.value().size())
        return 0;
    return it.value().at(idx);
}

quint64 KeyboardHook::todayTotal() const
{
    return dayTotal(m_today);
}

quint64 KeyboardHook::todayMax() const
{
    DayCountMap::const_iterator it = m_days.constFind(m_today);
    if (it == m_days.constEnd())
        return 0;

    quint64 m = 0;
    const DayCounts &v = it.value();
    for (int i = 0; i < v.size(); ++i)
    {
        if (v.at(i) > m)
            m = v.at(i);
    }
    return m;
}

QList<QDate> KeyboardHook::days() const
{
    return m_days.keys();
}

DayCounts KeyboardHook::dayCounts(const QDate &d) const
{
    DayCountMap::const_iterator it = m_days.constFind(d);
    if (it == m_days.constEnd())
        return DayCounts(kCountSize, 0);
    return it.value();
}

quint64 KeyboardHook::dayTotal(const QDate &d) const
{
    DayCountMap::const_iterator it = m_days.constFind(d);
    if (it == m_days.constEnd())
        return 0;

    quint64 s = 0;
    const DayCounts &v = it.value();
    for (int i = 0; i < v.size(); ++i)
        s += v.at(i);
    return s;
}

quint64 KeyboardHook::maxDayTotal() const
{
    quint64 m = 0;
    for (DayCountMap::const_iterator it = m_days.constBegin(); it != m_days.constEnd(); ++it)
    {
        quint64 s = 0;
        const DayCounts &v = it.value();
        for (int i = 0; i < v.size(); ++i)
            s += v.at(i);
        if (s > m)
            m = s;
    }
    return m;
}

quint64 KeyboardHook::allTotal() const
{
    quint64 s = 0;
    for (DayCountMap::const_iterator it = m_days.constBegin(); it != m_days.constEnd(); ++it)
    {
        const DayCounts &v = it.value();
        for (int i = 0; i < v.size(); ++i)
            s += v.at(i);
    }
    return s;
}

// ---------------- 存盘 ----------------

QString KeyboardHook::weekFilePath(const QDate &anyDayInWeek) const
{
    return m_dir + "/keyheat-" + weekTag(anyDayInWeek) + ".dat";
}

bool KeyboardHook::save() const
{
    // 用 m_today 而不是 currentDate()。程序如果跨了午夜还没人敲键盘，
    // m_today 会停在昨天，而 m_days 里装的正好就是昨天那一周的数据，
    // 这样写下去才是对的。
    QFile f(weekFilePath(m_today));
    if (!f.open(QIODevice::WriteOnly))
        return false;

    QDataStream ds(&f);
    ds.setVersion(QDataStream::Qt_5_12);

    ds << kFileMagic;
    ds << kFileVersion;
    ds << quint32(m_days.size());

    for (DayCountMap::const_iterator it = m_days.constBegin(); it != m_days.constEnd(); ++it)
    {
        ds << it.key().toString(Qt::ISODate);

        const DayCounts &v = it.value();
        for (int i = 0; i < kCountSize; ++i)
            ds << (i < v.size() ? v.at(i) : quint64(0));
    }

    f.close();
    return true;
}

bool KeyboardHook::load()
{
    DayCountMap days;
    if (!readFile(weekFilePath(QDate::currentDate()), days))
        return false;

    m_days  = days;
    m_today = QDate::currentDate();
    dropOtherWeeks();
    dayRef(m_today);
    return true;
}

bool KeyboardHook::readFile(const QString &path, DayCountMap &out)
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

    // 版本对不上就当没读到，从零开始，别硬解析
    if (magic != kFileMagic || ver != kFileVersion)
        return false;

    DayCountMap tmp;
    for (quint32 i = 0; i < n; ++i)
    {
        QString s;
        ds >> s;

        DayCounts v(kCountSize, 0);
        for (int k = 0; k < kCountSize; ++k)
            ds >> v[k];

        const QDate d = QDate::fromString(s, Qt::ISODate);
        if (d.isValid())
            tmp.insert(d, v);
    }
    f.close();

    if (ds.status() != QDataStream::Ok)
        return false;

    out = tmp;
    return true;
}

QString idxName(int idx)
{
    if (idx <= 0 || idx >= kKeyCount)
        return QString("?");

    UINT scan = MapVirtualKeyA(static_cast<UINT>(idx), MAPVK_VK_TO_VSC);

    // 方向键、Ins/Del/Home/End/PgUp/PgDn 这些是"扩展键"，
    // 查询名字时扫描码要带上扩展位，不然查出来是数字小键盘上的同名键。
    switch (idx)
    {
    case VK_LEFT:
    case VK_RIGHT:
    case VK_UP:
    case VK_DOWN:
    case VK_HOME:
    case VK_END:
    case VK_PRIOR:
    case VK_NEXT:
    case VK_INSERT:
    case VK_DELETE:
    case VK_DIVIDE:
    case VK_NUMLOCK:
        scan |= 0x100;
        break;
    default:
        break;
    }

    char buf[64] = { 0 };
    const LONG lparam = static_cast<LONG>(scan) << 16;
    if (GetKeyNameTextA(lparam, buf, sizeof(buf)) > 0)
        return QString::fromLocal8Bit(buf);

    return QString("VK_%1").arg(idx, 2, 16, QChar('0')).toUpper();
}
