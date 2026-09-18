#include "keyboardhook.h"
#include "appweeks.h"

#include <QFile>
#include <QDataStream>
#include <QStringList>

#include <algorithm>

// 数据文件开头放这两个东西用来认格式。以后要是再改存储结构，
// 把 kFileVersion 加一，读到对不上的版本就直接忽略，不至于硬解析出一堆垃圾。
// v2 = 一天 256 项键盘计数。
static const quint32 kFileMagic   = 0x4B485354;   // 'KHST'
static const quint32 kFileVersion = 2;

// 组合键是**另一个文件**，所以它有自己的一对 magic/version。
// 不塞进上面那个文件里，是为了不动 keyheat 的版本号——改了版本号，
// 用户之前攒下来的周文件就全读不出来了。
// v1 = 一天一张"组合键编码 -> 次数"的表。
static const quint32 kComboMagic   = 0x434D424F;   // 'CMBO'
static const quint32 kComboVersion = 1;

namespace {

// 这个键本身是不是修饰键。修饰键按下去不算一个"组合"，
// 不然 Ctrl+C 会同时记一笔 "Ctrl" 和一笔 "Ctrl+C"。
bool isModifierKey(int vk)
{
    switch (vk)
    {
    case VK_SHIFT:   case VK_LSHIFT:   case VK_RSHIFT:
    case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
    case VK_MENU:    case VK_LMENU:    case VK_RMENU:
    case VK_LWIN:    case VK_RWIN:
        return true;
    default:
        return false;
    }
}

// 这一下按下去的时候，还按着哪几个修饰键。
//
// 直接问系统，而不是自己维护一套"按下了/抬起来了"的状态机——状态机得额外
// 处理 KEYUP、还得处理切窗口之后按键状态丢失的情况，容易出错。
// GetAsyncKeyState 就是读一下按键状态，很便宜，放在钩子回调里没问题。
int heldMods()
{
    int m = 0;
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) m |= kModCtrl;
    if (GetAsyncKeyState(VK_SHIFT)   & 0x8000) m |= kModShift;
    if (GetAsyncKeyState(VK_MENU)    & 0x8000) m |= kModAlt;
    if ((GetAsyncKeyState(VK_LWIN) & 0x8000) || (GetAsyncKeyState(VK_RWIN) & 0x8000))
        m |= kModWin;
    return m;
}

quint64 sumOf(const DayCounts &v)
{
    quint64 s = 0;
    for (int i = 0; i < v.size(); ++i)
        s += v.at(i);
    return s;
}

}  // namespace

KeyboardHook *KeyboardHook::s_self = nullptr;

KeyboardHook::KeyboardHook(const QString &storeDir, QObject *parent)
    : QObject(parent)
    , m_dir(storeDir)
    , m_hook(nullptr)
    , m_today(QDate::currentDate())
    , m_lastVk(0)
    , m_lastTick(0)
{
    dayRef(m_today);     // 保证"今天"这条记录一定存在，后面查的时候不用到处判空
    comboRef(m_today);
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

    // 顺手看看这一下是不是个组合键。修饰键自己不算。
    const int mods = heldMods();
    if (mods != 0 && !isModifierKey(vk))
        bumpCombo((quint32(mods) << 8) | quint32(vk));
}

// 确认"今天"还是不是那个今天。程序可能一直开着跨了午夜，所以每记一笔都要走一遍。
// 这么写是为了让键盘计数和组合键共用同一套翻页逻辑——两边各写一遍迟早会走岔。
void KeyboardHook::ensureToday()
{
    // QDate::currentDate() 就是读一次系统时间，比一次键盘中断本身还便宜，放这儿没问题。
    const QDate nowDate = QDate::currentDate();
    if (nowDate == m_today)
        return;

    if (weekStart(nowDate) != weekStart(m_today))
    {
        // 跨周了。这会儿 m_today 还停在上一周，所以这次 save 正好落到
        // 上一周的文件里，等于顺手把上一周归档。平时每 60 秒也会自动存一次，
        // 所以就算这一步失败了，上一周的数据也早就在盘上了。
        save();
        m_days.clear();
        m_combos.clear();
    }
    else
    {
        dropOtherWeeks();
    }

    m_today = nowDate;
    load();              // 新的一周可能已经有存档（比如今天早些时候跑过一次）
    dayRef(m_today);
    comboRef(m_today);
}

void KeyboardHook::bump(int vk)
{
    if (vk < 0 || vk >= kCountSize)
        return;

    ensureToday();
    dayRef(m_today)[vk]++;
}

void KeyboardHook::bumpCombo(quint32 code)
{
    ensureToday();
    comboRef(m_today)[code]++;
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
    {
        m_days.remove(old.at(i));
        m_combos.remove(old.at(i));   // 组合键那份跟着一起丢，两边别走岔
    }
}

DayCounts &KeyboardHook::dayRef(const QDate &d)
{
    DayCountMap::iterator it = m_days.find(d);
    if (it == m_days.end())
        it = m_days.insert(d, DayCounts(kCountSize, 0));
    return it.value();
}

DayCombos &KeyboardHook::comboRef(const QDate &d)
{
    DayComboMap::iterator it = m_combos.find(d);
    if (it == m_combos.end())
        it = m_combos.insert(d, DayCombos());
    return it.value();
}

// 今天按得最多的几个组合键。排完再截断，别一边遍历一边排序。
QList<QPair<quint32, quint64> > KeyboardHook::todayTopCombos(int n) const
{
    QList<QPair<quint32, quint64> > out;

    DayComboMap::const_iterator it = m_combos.constFind(m_today);
    if (it == m_combos.constEnd())
        return out;

    const DayCombos &m = it.value();
    for (DayCombos::const_iterator jt = m.constBegin(); jt != m.constEnd(); ++jt)
        out.append(qMakePair(jt.key(), jt.value()));

    std::sort(out.begin(), out.end(),
              [](const QPair<quint32, quint64> &a, const QPair<quint32, quint64> &b)
              {
                  return a.second > b.second;
              });

    if (n >= 0 && out.size() > n)
        out = out.mid(0, n);
    return out;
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
    return sumOf(it.value());
}

quint64 KeyboardHook::maxDayTotal() const
{
    quint64 m = 0;
    for (DayCountMap::const_iterator it = m_days.constBegin(); it != m_days.constEnd(); ++it)
    {
        const quint64 s = sumOf(it.value());
        if (s > m)
            m = s;
    }
    return m;
}

quint64 KeyboardHook::allTotal() const
{
    quint64 s = 0;
    for (DayCountMap::const_iterator it = m_days.constBegin(); it != m_days.constEnd(); ++it)
        s += sumOf(it.value());
    return s;
}

// ---------------- 存盘 ----------------

QString KeyboardHook::weekFilePath(const QDate &anyDayInWeek) const
{
    return m_dir + "/keyheat-" + weekTag(anyDayInWeek) + ".dat";
}

QString KeyboardHook::comboFilePath(const QDate &anyDayInWeek) const
{
    return m_dir + "/combo-" + weekTag(anyDayInWeek) + ".dat";
}

bool KeyboardHook::save() const
{
    // 两块数据两个文件，各存各的。任意一个失败都算失败——调用方（跨周归档、
    // 关窗口）只看返回值，不该出现"存了一半"这种状态。
    const bool a = saveKeys();
    const bool b = saveCombos();
    return a && b;
}

bool KeyboardHook::saveKeys() const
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

bool KeyboardHook::saveCombos() const
{
    QFile f(comboFilePath(m_today));
    if (!f.open(QIODevice::WriteOnly))
        return false;

    QDataStream ds(&f);
    ds.setVersion(QDataStream::Qt_5_12);

    ds << kComboMagic;
    ds << kComboVersion;
    ds << quint32(m_combos.size());

    for (DayComboMap::const_iterator it = m_combos.constBegin(); it != m_combos.constEnd(); ++it)
    {
        ds << it.key().toString(Qt::ISODate);

        const DayCombos &m = it.value();
        ds << quint32(m.size());
        for (DayCombos::const_iterator jt = m.constBegin(); jt != m.constEnd(); ++jt)
        {
            // 存的是编码，不是 "Ctrl+C" 这种字符串——省地方，而且以后想改
            // 组合键的显示样子（比如把 Ctrl 写成 ^）不用动存储格式。
            ds << quint32(jt.key()) << quint64(jt.value());
        }
    }

    f.close();
    return true;
}

bool KeyboardHook::load()
{
    const QDate today = QDate::currentDate();

    DayCountMap days;
    if (readFile(weekFilePath(today), days))
        m_days = days;

    DayComboMap combos;
    if (readComboFile(comboFilePath(today), combos))
        m_combos = combos;

    // 两个文件都可能不存在（比如第一次跑、或者这周刚开头），所以不因为它们
    // 读不到就返回 false——只要内存里那几张表是干净的就行。
    m_today = today;
    dropOtherWeeks();
    dayRef(m_today);
    comboRef(m_today);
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

bool KeyboardHook::readComboFile(const QString &path, DayComboMap &out)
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

    if (magic != kComboMagic || ver != kComboVersion)
        return false;

    DayComboMap tmp;
    for (quint32 i = 0; i < n; ++i)
    {
        QString s;
        ds >> s;

        quint32 cnt = 0;
        ds >> cnt;

        DayCombos m;
        for (quint32 j = 0; j < cnt; ++j)
        {
            quint32 code = 0;
            quint64 hits = 0;
            ds >> code >> hits;
            m.insert(code, hits);
        }

        const QDate d = QDate::fromString(s, Qt::ISODate);
        if (d.isValid())
            tmp.insert(d, m);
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

// 组合键编码 -> "Ctrl+Shift+S"。
// 修饰键的顺序写死成 Ctrl / Shift / Alt / Win，这样 "Shift+Ctrl+S" 和 "Ctrl+Shift+S"
// 不会变成两个不同的东西——编码里本来就是一串位，不带顺序，显示的时候得统一。
QString comboName(quint32 code)
{
    if (code == 0)
        return QString();

    const int mods = int((code >> 8) & 0xFF);
    const int vk   = int(code & 0xFF);

    QStringList parts;
    if (mods & kModCtrl)  parts << "Ctrl";
    if (mods & kModShift) parts << "Shift";
    if (mods & kModAlt)   parts << "Alt";
    if (mods & kModWin)   parts << "Win";
    parts << idxName(vk);

    return parts.join("+");
}
