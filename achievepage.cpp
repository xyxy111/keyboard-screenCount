#include "achievepage.h"
#include "appweeks.h"
#include "theme.h"

#include <QDir>
#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPaintEvent>
#include <QPolygonF>
#include <QVBoxLayout>

// 四位数往上加千分位。mainwindow.cpp 里也有一个一模一样的——就十几行，
// 为它单开一个头文件不值当，先在两边各放一份。
static QString commaNum(quint64 n)
{
    const QString s = QString::number(n);
    QString out;
    for (int i = 0; i < s.size(); ++i)
    {
        if (i > 0 && (s.size() - i) % 3 == 0)
            out += QLatin1Char(',');
        out += s.at(i);
    }
    return out;
}

// ==================== 成就清单 ====================
//
// 三十条，分六类。顺序就是界面上从左到右、从上到下的顺序，
// 所以同类的一定挨在一起。
//
//   [0..3]   累计——敲了多少
//   [4..5]   手速——单日最多敲了多少
//   [6..9]   坚持——连着记了多少天
//   [10..11] 在场——一共记了多少天
//   [12..15] 覆盖——碰过多少种键
//   [16..29] 趣味
//
// ★ 这份清单和 compute() 里那段赋值是**按下标一一对应**的。
//   在中间插一条、或者调个顺序，就得跟着改那边；改错了不会编译报错，
//   只会显示成"名字写着累计 10 万、进度条走的是单日最高"，很难发现。
struct AchDef
{
    const char *name;
    const char *desc;
    quint64     target;
};

static const AchDef kDefs[] =
{
    // ---- 累计 ----
    { "启程",         "累计敲下 1,000 次",        1000ULL    },
    { "万次敲击",     "累计敲下 10,000 次",       10000ULL   },
    { "十万俱乐部",   "累计敲下 100,000 次",      100000ULL  },
    { "百万里程碑",   "累计敲下 1,000,000 次",    1000000ULL },

    // ---- 手速 ----
    { "手速爆发",     "单日敲下 10,000 次",       10000ULL   },
    { "一日千里",     "单日敲下 25,000 次",       25000ULL   },

    // ---- 坚持 ----
    { "三日不辍",     "连续记录 3 天",            3ULL       },
    { "一周不断",     "连续记录 7 天",            7ULL       },
    { "月度坚持",     "连续记录 30 天",           30ULL      },
    { "百日筑基",     "连续记录 100 天",          100ULL     },

    // ---- 在场 ----
    { "百日在场",     "有记录满 100 天",          100ULL     },
    { "一年之约",     "有记录满 365 天",          365ULL     },

    // ---- 覆盖 ----
    { "键盘全收集",   "敲过 80 个不同的键",       80ULL      },
    { "字母表大师",   "26 个字母键全敲过",        26ULL      },
    { "数字键全通",   "0~9 十个数字键全敲过",     10ULL      },
    { "功能键探险家", "F1~F12 全敲过",            12ULL      },

    // ---- 趣味 ----
    { "空格之王",     "空格键累计敲下 50,000 次", 50000ULL   },
    { "退格人生",     "退格键累计敲下 5,000 次",  5000ULL    },
    { "回车狂人",     "回车键累计敲下 50,000 次", 50000ULL   },
    { "复制粘贴大师", "Ctrl 键累计敲下 20,000 次", 20000ULL  },
    { "标点爱好者",   "标点符号键累计 50,000 次", 50000ULL   },
    { "大键位征服者", "Shift/Ctrl/Alt/回车/Tab/退格 各 10,000 次", 10000ULL },
    { "一键钟情",     "有某个键累计敲了 100,000 次", 100000ULL },
    { "左右互搏",     "左手和右手各敲够 100,000 次", 100000ULL },
    { "雨露均沾",     "26 个字母键每个都敲过 1,000 次", 1000ULL },
    { "键位老友",     "有 80 个键各敲过 100 次",     80ULL     },
    { "方向感",       "上下左右四个方向键各 5,000 次", 5000ULL  },
    { "周末战士",     "周末单日敲下 20,000 次",      20000ULL  },
    { "F5 战士",      "F5 累计敲下 1,000 次",        1000ULL   },
    { "逃脱大师",     "Esc 累计敲下 2,000 次",       2000ULL   },
};

static const int kDefCount = int(sizeof(kDefs) / sizeof(kDefs[0]));

// ---- 分类用的键位表 ----

// 一只手管哪些键。空格是两根拇指分的，两边都不算——不然"左右互搏"白送一半。
static const int kLeftKeys[] =
{
    VK_OEM_3, '1', '2', '3', '4', '5',
    VK_TAB, 'Q', 'W', 'E', 'R', 'T',
    VK_CAPITAL, 'A', 'S', 'D', 'F', 'G',
    VK_LSHIFT, 'Z', 'X', 'C', 'V', 'B',
    VK_LCONTROL, VK_LWIN, VK_LMENU,
};

static const int kRightKeys[] =
{
    '6', '7', '8', '9', '0', VK_OEM_MINUS, VK_OEM_PLUS, VK_BACK,
    'Y', 'U', 'I', 'O', 'P', VK_OEM_4, VK_OEM_6, VK_OEM_5,
    'H', 'J', 'K', 'L', VK_OEM_1, VK_OEM_7, VK_RETURN,
    'N', 'M', VK_OEM_COMMA, VK_OEM_PERIOD, VK_OEM_2, VK_RSHIFT,
    VK_RMENU, VK_RWIN, VK_APPS, VK_RCONTROL,
    // 编辑键区和方向键都在右手边
    VK_INSERT, VK_HOME, VK_PRIOR, VK_DELETE, VK_END, VK_NEXT,
    VK_UP, VK_LEFT, VK_DOWN, VK_RIGHT,
};

// 标点符号。逗号句号那些在键盘右边，分号引号在中间，反引号在左上角。
static const int kPunctKeys[] =
{
    VK_OEM_3, VK_OEM_MINUS, VK_OEM_PLUS,
    VK_OEM_4, VK_OEM_6, VK_OEM_5,
    VK_OEM_1, VK_OEM_7,
    VK_OEM_COMMA, VK_OEM_PERIOD, VK_OEM_2,
};

// "大键位征服者"看的六个键：Shift / Ctrl / Alt / 回车 / Tab / 退格。
// 修饰键左右各有一份，这里把左右合成一个数——"Shift 敲够了"就算，
// 不必左边右边各来一遍。
//
// ★ 别把 VK_SHIFT / VK_CONTROL / VK_MENU（不分左右的那三个）算进来。
//   低级键盘钩子报上来的永远是带左右的那些，这三个恒为 0；而这个成就取的是
//   六个里的**最小值**，掺进去一个恒为 0 的，它就永远解锁不了了。踩过。
static const int kBigShift[] = { VK_LSHIFT, VK_RSHIFT };
static const int kBigCtrl[]  = { VK_LCONTROL, VK_RCONTROL };
static const int kBigAlt[]   = { VK_LMENU, VK_RMENU };
static const int kBigEnter[] = { VK_RETURN };
static const int kBigTab[]   = { VK_TAB };
static const int kBigBack[]  = { VK_BACK };

static const int kCtrlKeys[] = { VK_LCONTROL, VK_RCONTROL };

// "方向感"看的四个方向键。四个都得够，所以取最小值。
static const int kArrowKeys[] = { VK_UP, VK_LEFT, VK_DOWN, VK_RIGHT };

// 一组键加起来一共敲了多少次
static quint64 sumKeys(const QVector<quint64> &keySum, const int *vks, int n)
{
    quint64 s = 0;
    for (int i = 0; i < n; ++i)
    {
        const int vk = vks[i];
        if (vk >= 0 && vk < keySum.size())
            s += keySum.at(vk);
    }
    return s;
}

// 一段连续的虚拟键码里，碰过几个。字母键的 VK 正好是 'A'~'Z'，
// 数字键是 '0'~'9'，F1~F12 是 0x70~0x7B。
static int countRange(const QVector<quint64> &keySum, int lo, int hi)
{
    int c = 0;
    for (int vk = lo; vk <= hi; ++vk)
    {
        if (vk >= 0 && vk < keySum.size() && keySum.at(vk) > 0)
            ++c;
    }
    return c;
}

// 一组键里最少那个敲了多少次。这是"这一组每个都够了"的判据——
// 最少那个都过线，整组就都过线了。
//
// ★ 表里千万别掺"恒为 0"的键（比如 VK_SHIFT / VK_CONTROL / VK_MENU 这三个
//   不分左右的码——低级键盘钩子报上来的永远是带左右的那些），掺一个进来
//   最小值就永远是 0，这条成就再也解锁不了。踩过一次。
static quint64 minKeys(const QVector<quint64> &keySum, const int *vks, int n)
{
    quint64 m = 0;
    for (int i = 0; i < n; ++i)
    {
        const int vk = vks[i];
        const quint64 v = (vk >= 0 && vk < keySum.size()) ? keySum.at(vk) : 0;
        if (i == 0 || v < m)
            m = v;
    }
    return m;
}

// 一段连续的虚拟键码里，最少那个敲了多少次。用法同上（"26 个字母键全敲够"）。
static quint64 minRange(const QVector<quint64> &keySum, int lo, int hi)
{
    quint64 m = 0;
    for (int vk = lo; vk <= hi; ++vk)
    {
        const quint64 v = (vk >= 0 && vk < keySum.size()) ? keySum.at(vk) : 0;
        if (vk == lo || v < m)
            m = v;
    }
    return m;
}

// ==================== 三十条成就 ====================

// 两列。三十条正好排十五行。
static const int    kCols    = 2;
static const double kColGap  = 30.0;

// 行高的上下限。下限保证"名字 + 说明"两行字不叠在一起，上限是免得窗口拉得老高时
// 十五行散得像十五页。中间那档按可用高度摊。
static const double kMinRowH = 46.0;
static const double kMaxRowH = 76.0;

AchListWidget::AchListWidget(QWidget *parent)
    : QWidget(parent)
{
    // 700 是给两列留的最低限度。切页那排药丸本身就要 770 出头，
    // 所以这个值实际上不会把窗口顶大，只是防一手异常情况。
    setMinimumWidth(700);
    setMinimumHeight(int(kMinRowH * 3));   // 真正的下限等 setItems() 知道有几条再报
    setAutoFillBackground(false);
}

void AchListWidget::setItems(const QVector<Achievement> &items)
{
    m_items = items;

    // 行高压到 kMinRowH 就顶不住了，所以控件至少得有"行数 × kMinRowH"这么高。
    // 报给布局，窗口自然就不会被拉得比这更矮——比冒出一根滚动条干净。
    const int rows = (m_items.size() + kCols - 1) / kCols;
    setMinimumHeight(int(kMinRowH * rows));

    update();
}

void AchListWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);

    const int n = m_items.size();
    if (n <= 0)
        return;

    const Theme &t = theme();

    const int    rows = (n + kCols - 1) / kCols;
    const double rowH = qBound(kMinRowH, height() / double(rows), kMaxRowH);
    const double colW = (width() - kColGap * (kCols - 1)) / kCols;
    if (colW < 180.0)
        return;

    // 行高被上限卡住时底下会多出一截，把整块居中，别全堆在顶上
    const double top0 = qMax(0.0, (height() - rowH * rows) / 2.0);

    // ---- 行与行之间的分隔线。先画，而且关掉抗锯齿：一条 1 像素的横线开着
    //      抗锯齿会糊成两像素的灰边，看着像没对齐。----
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(QPen(t.line, 1.0));
    for (int r = 1; r < rows; ++r)
    {
        const double y = top0 + r * rowH;
        for (int c = 0; c < kCols; ++c)
        {
            const double cx = c * (colW + kColGap);
            p.drawLine(QPointF(cx + 4.0, y), QPointF(cx + colW - 4.0, y));
        }
    }

    p.setRenderHint(QPainter::Antialiasing, true);

    const double badgeR = qMin(15.0, rowH * 0.30);
    const double barH   = 6.0;
    const double pctW   = 50.0;
    const double barW   = qBound(90.0, colW * 0.24, 170.0);

    QFont nameFont = font();
    nameFont.setPixelSize(14);
    QFont descFont = font();
    descFont.setPixelSize(12);
    QFont pctFont = font();
    pctFont.setPixelSize(12);
    pctFont.setBold(true);

    const QFontMetrics fmName(nameFont);
    const QFontMetrics fmDesc(descFont);

    for (int i = 0; i < n; ++i)
    {
        const Achievement &a = m_items.at(i);

        const double cx0 = (i % kCols) * (colW + kColGap);
        const double top = top0 + (i / kCols) * rowH;
        const double cy  = top + rowH / 2.0;

        const double barX  = cx0 + colW - 4.0 - pctW - barW;
        const double textX = cx0 + 4.0 + badgeR * 2.0 + 14.0;
        const double textW = qMax(60.0, barX - textX - 16.0);

        // ---- 左边那个圆徽章 ----
        const QRectF badge(cx0 + 4.0, cy - badgeR, badgeR * 2.0, badgeR * 2.0);

        if (a.got)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(t.primary);
            p.drawEllipse(badge);

            // 对勾自己画，不用字体里的 "✓"：那个字符不是每台机器都有，
            // 缺了就是个方框，还不好发现。
            QPen pen(t.onPrimary, qMax(1.6, badgeR * 0.17));
            pen.setCapStyle(Qt::RoundCap);
            pen.setJoinStyle(Qt::RoundJoin);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);

            const QPointF c = badge.center();
            const double  s = badgeR * 0.5;
            QPolygonF tick;
            tick << QPointF(c.x() - s * 0.80, c.y() + s * 0.05)
                 << QPointF(c.x() - s * 0.15, c.y() + s * 0.65)
                 << QPointF(c.x() + s * 0.85, c.y() - s * 0.60);
            p.drawPolyline(tick);
        }
        else
        {
            p.setPen(Qt::NoPen);
            p.setBrush(t.surfaceSoft);
            p.drawEllipse(badge);

            p.setPen(QPen(t.line, 1.0));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(badge);

            // 中间一个小点。空着一个圈看着像没画完，点一下才像个"没点亮"的徽章。
            p.setPen(Qt::NoPen);
            p.setBrush(t.textFaint);
            p.drawEllipse(badge.center(), badgeR * 0.24, badgeR * 0.24);
        }

        // ---- 名字 + 说明。窗口拉窄时宁可出省略号，也不要让字压到进度条上。----
        p.setFont(nameFont);
        p.setPen(a.got ? t.textStrong : t.textMuted);
        p.drawText(QRectF(textX, top + rowH * 0.14, textW, rowH * 0.40),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   fmName.elidedText(a.name, Qt::ElideRight, int(textW)));

        p.setFont(descFont);
        p.setPen(t.textFaint);
        p.drawText(QRectF(textX, top + rowH * 0.54, textW, rowH * 0.34),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   fmDesc.elidedText(a.desc, Qt::ElideRight, int(textW)));

        // ---- 进度条 ----
        double frac = (a.target > 0) ? double(a.value) / double(a.target) : 0.0;
        if (frac < 0.0) frac = 0.0;
        if (frac > 1.0) frac = 1.0;

        p.setPen(Qt::NoPen);
        p.setBrush(t.track);
        p.drawRoundedRect(QRectF(barX, cy - barH / 2.0, barW, barH), barH / 2.0, barH / 2.0);

        if (frac > 0.0)
        {
            // 进度极小的时候圆角会把它画成一个点，所以给个最小宽度——
            // 正好等于高度，画出来是个小圆头，不至于看不见。
            const double fw = qMax(barH, barW * frac);
            p.setBrush(a.got ? t.primary : t.accent);
            p.drawRoundedRect(QRectF(barX, cy - barH / 2.0, fw, barH), barH / 2.0, barH / 2.0);
        }

        // ---- 百分比 ----
        p.setFont(pctFont);
        p.setPen(a.got ? t.primary : t.textMuted);
        p.drawText(QRectF(barX + barW + 8.0, cy - rowH * 0.24, pctW - 8.0, rowH * 0.48),
                   Qt::AlignRight | Qt::AlignVCenter,
                   QString("%1%").arg(int(frac * 100.0 + 0.5)));
    }
}

// ==================== 成就页 ====================

AchievePage::AchievePage(KeyboardHook *hook, const QString &dataDir, QWidget *parent)
    : QWidget(parent)
    , m_hook(hook)
    , m_dir(dataDir)
    , m_hero(nullptr)
    , m_heroKey(nullptr)
    , m_heroVal(nullptr)
    , m_heroInfo(nullptr)
    , m_list(nullptr)
    , m_scanned(false)
{
    m_oldKeySum = QVector<quint64>(kKeyCount, 0);

    // ---- 顶上那张总览卡片 ----
    // 用 QFrame 而不是 QWidget：QWidget 直接用样式表设 background 是不画的，
    // 要么加 WA_StyledBackground、要么换个本来就支持的类。缩小面板那张卡片同理。
    m_hero = new QFrame(this);
    m_hero->setObjectName("achHero");

    QHBoxLayout *hl = new QHBoxLayout(m_hero);
    hl->setContentsMargins(18, 12, 18, 12);
    hl->setSpacing(12);

    // 字号一律走 QFont，不写进样式表。样式表里的 font-size 要等控件被 polish
    // 之后才落到控件字体上，那会儿量出来的宽度跟实际画的不是一套。
    m_heroKey = new QLabel("已解锁", m_hero);
    QFont fk = m_heroKey->font();
    fk.setPixelSize(13);
    m_heroKey->setFont(fk);

    m_heroVal = new QLabel("—", m_hero);
    QFont fv = m_heroVal->font();
    fv.setPixelSize(26);
    fv.setBold(true);
    m_heroVal->setFont(fv);

    m_heroInfo = new QLabel("—", m_hero);
    QFont fi = m_heroInfo->font();
    fi.setPixelSize(13);
    m_heroInfo->setFont(fi);

    // 左边两段沉到底，跟大号数字坐在同一条基线上；右边那段也一起沉下去。
    hl->addWidget(m_heroKey,  0, Qt::AlignBottom);
    hl->addWidget(m_heroVal,  0, Qt::AlignBottom);
    hl->addStretch();
    hl->addWidget(m_heroInfo, 0, Qt::AlignBottom);

    // ---- 下面三十条成就 ----
    m_list = new AchListWidget(this);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);
    root->addWidget(m_hero);
    root->addWidget(m_list, 1);

    applyTheme();
    compute();
}

// 把"历史数据"里所有旧周扫一遍，汇总成两份东西：
//   m_oldPerDay —— 日期 -> 那天敲了多少次（算累计、连续天数用）
//   m_oldKeySum —— 每个键一共敲了多少次（算覆盖面、趣味成就用）
//
// 每天的 256 项明细不留——没人用，白占内存。
//
// ★ 当前这一周要跳过。它在内存里一直涨，而且每 60 秒就落一次盘，
//   磁盘上那份是旧的。要是连它一起算，下面 compute() 再把内存里这份加一遍，
//   就变成重复计算了。
void AchievePage::scanOldWeeks()
{
    m_oldPerDay.clear();
    m_oldKeySum = QVector<quint64>(kKeyCount, 0);

    // 文件名是 keyheat-<周一>_<周日>.dat，日期部分定长，所以按名字排序就是按时间排序。
    const QString curFile = "keyheat-" + weekTag(QDate::currentDate()) + ".dat";

    QDir dir(m_dir);
    const QStringList files = dir.entryList(QStringList() << "keyheat-*.dat",
                                            QDir::Files, QDir::Name);

    for (int i = 0; i < files.size(); ++i)
    {
        if (files.at(i) == curFile)
            continue;

        DayCountMap week;
        if (!KeyboardHook::readFile(dir.filePath(files.at(i)), week))
            continue;   // 格式对不上（旧版本写的、或者文件坏了）就当没这周

        for (DayCountMap::const_iterator it = week.constBegin(); it != week.constEnd(); ++it)
        {
            const DayCounts &v = it.value();

            quint64 sum = 0;
            const int lim = qMin(v.size(), int(kKeyCount));
            for (int k = 0; k < lim; ++k)
            {
                sum += v.at(k);
                m_oldKeySum[k] += v.at(k);
            }
            m_oldPerDay.insert(it.key(), sum);
        }
    }

    m_scanned     = true;
    m_scannedWeek = weekStart(QDate::currentDate());
}

void AchievePage::reload()
{
    // 磁盘上那批文件是死的，扫一次就够了。只有换了周才需要重扫——
    // 那会儿上一周刚被归档成一个新文件。
    if (!m_scanned || weekStart(QDate::currentDate()) != m_scannedWeek)
        scanOldWeeks();

    compute();
}

void AchievePage::refresh()
{
    // 正常流程是切到这一页时 reload() 已经扫过了，这里兜个底
    // （比如哪天改成"启动直接恢复在成就页"）。
    if (!m_scanned)
    {
        reload();
        return;
    }

    compute();
}

void AchievePage::compute()
{
    // ---- 把"旧周"和"本周"合成一份：日期 -> 当天敲了多少次 ----
    // QMap 是隐式共享的，这一行并不真拷；下面 insert 的时候才分离，
    // 也就两百来项，每半秒走一遍不心疼。
    QMap<QDate, quint64> perDay = m_oldPerDay;
    QVector<quint64>     keySum = m_oldKeySum;

    const QList<QDate> days = m_hook->days();
    for (int i = 0; i < days.size(); ++i)
    {
        const QDate d = days.at(i);
        perDay.insert(d, m_hook->dayTotal(d));

        const DayCounts v = m_hook->dayCounts(d);
        const int lim = qMin(v.size(), int(kKeyCount));
        for (int k = 0; k < lim; ++k)
            keySum[k] += v.at(k);
    }

    // ---- 累计 / 单日最高 / 有记录天数 / 日期跨度 ----
    quint64 total      = 0;
    quint64 maxDay     = 0;
    int     activeDays = 0;
    QDate   lo, hi;

    for (QMap<QDate, quint64>::const_iterator it = perDay.constBegin();
         it != perDay.constEnd(); ++it)
    {
        const quint64 n = it.value();

        total += n;
        if (n > 0)
            ++activeDays;
        if (n > maxDay)
            maxDay = n;

        if (!lo.isValid() || it.key() < lo) lo = it.key();
        if (!hi.isValid() || it.key() > hi) hi = it.key();
    }

    // ---- 最长连续记录了多少天 ----
    // 从最早那天起一天一天往后走。没记录的日子在表里根本不存在，
    // 所以必须按日期走，不能按表的项走——按项走会把"中间空了一个月"
    // 当成是连着的。
    int bestStreak = 0;
    int run        = 0;
    for (QDate d = lo; d.isValid() && d <= hi; d = d.addDays(1))
    {
        if (perDay.value(d, 0) > 0)
        {
            ++run;
            if (run > bestStreak)
                bestStreak = run;
        }
        else
        {
            run = 0;
        }
    }

    // ---- 周末单日最高 ----
    // QDate::dayOfWeek()：1=周一 … 6=周六、7=周日。
    quint64 weekendMax = 0;
    for (QMap<QDate, quint64>::const_iterator it = perDay.constBegin();
         it != perDay.constEnd(); ++it)
    {
        const int dow = it.key().dayOfWeek();
        if ((dow == 6 || dow == 7) && it.value() > weekendMax)
            weekendMax = it.value();
    }

    // ---- 覆盖面 ----
    // distinct 是"碰过几个键"，deepKeys 是"其中敲够 100 次的有几个"。
    // 后者比前者难得多（碰一下就算 vs 真敲进去 100 下），所以单独算一条成就。
    int distinct = 0;
    int deepKeys = 0;
    quint64 topKey = 0;
    for (int k = 0; k < keySum.size(); ++k)
    {
        if (keySum.at(k) > 0)
            ++distinct;
        if (keySum.at(k) >= 100)
            ++deepKeys;
        if (keySum.at(k) > topKey)
            topKey = keySum.at(k);
    }

    const int letters = countRange(keySum, 'A', 'Z');
    const int digits  = countRange(keySum, '0', '9');
    const int fkeys   = countRange(keySum, 0x70, 0x7B);   // VK_F1 ~ VK_F12

    // ---- 左右手 ----
    const quint64 leftSum  = sumKeys(keySum, kLeftKeys,
                                     int(sizeof(kLeftKeys) / sizeof(kLeftKeys[0])));
    const quint64 rightSum = sumKeys(keySum, kRightKeys,
                                     int(sizeof(kRightKeys) / sizeof(kRightKeys[0])));

    // ---- 趣味那几个 ----
    const quint64 punctSum = sumKeys(keySum, kPunctKeys,
                                     int(sizeof(kPunctKeys) / sizeof(kPunctKeys[0])));
    const quint64 ctrlSum  = sumKeys(keySum, kCtrlKeys,
                                     int(sizeof(kCtrlKeys) / sizeof(kCtrlKeys[0])));
    // 六个大键各自的累计，取最小那个——最少那个都够了，说明六个都够了
    const quint64 bigVals[6] = {
        sumKeys(keySum, kBigShift, 2),
        sumKeys(keySum, kBigCtrl,  2),
        sumKeys(keySum, kBigAlt,   2),
        sumKeys(keySum, kBigEnter, 1),
        sumKeys(keySum, kBigTab,   1),
        sumKeys(keySum, kBigBack,  1),
    };
    quint64 bigMin = bigVals[0];
    for (int i = 1; i < 6; ++i)
        bigMin = qMin(bigMin, bigVals[i]);

    // ---- 三十条成就。顺序跟 kDefs[] 一一对应，改那边就得改这边。----
    quint64 vals[kDefCount];
    vals[0]  = total;                       // 累计 1,000
    vals[1]  = total;                       // 累计 10,000
    vals[2]  = total;                       // 累计 100,000
    vals[3]  = total;                       // 累计 1,000,000
    vals[4]  = maxDay;                      // 单日 10,000
    vals[5]  = maxDay;                      // 单日 25,000
    vals[6]  = quint64(bestStreak);         // 连续 3 天
    vals[7]  = quint64(bestStreak);         // 连续 7 天
    vals[8]  = quint64(bestStreak);         // 连续 30 天
    vals[9]  = quint64(bestStreak);         // 连续 100 天
    vals[10] = quint64(activeDays);         // 有记录 100 天
    vals[11] = quint64(activeDays);         // 有记录 365 天
    vals[12] = quint64(distinct);           // 敲过 80 个键
    vals[13] = quint64(letters);            // 26 个字母键
    vals[14] = quint64(digits);             // 10 个数字键
    vals[15] = quint64(fkeys);              // 12 个功能键
    vals[16] = keySum.at(VK_SPACE);         // 空格 50,000
    vals[17] = keySum.at(VK_BACK);          // 退格 5,000
    vals[18] = keySum.at(VK_RETURN);        // 回车 50,000
    vals[19] = ctrlSum;                     // Ctrl 20,000
    vals[20] = punctSum;                    // 标点 50,000
    vals[21] = bigMin;                      // 六个大键各 10,000
    vals[22] = topKey;                      // 单个键 100,000
    vals[23] = qMin(leftSum, rightSum);     // 左右手各 100,000
    vals[24] = minRange(keySum, 'A', 'Z');  // 26 个字母键各 1,000
    vals[25] = quint64(deepKeys);           // 80 个键各 100 次
    vals[26] = minKeys(keySum, kArrowKeys, 4);   // 四个方向键各 5,000
    vals[27] = weekendMax;                  // 周末单日 20,000
    vals[28] = keySum.at(VK_F5);            // F5 1,000
    vals[29] = keySum.at(VK_ESCAPE);        // Esc 2,000

    QVector<Achievement> items;
    int gotCount = 0;

    for (int i = 0; i < kDefCount; ++i)
    {
        Achievement a;
        a.name   = QString::fromUtf8(kDefs[i].name);
        a.desc   = QString::fromUtf8(kDefs[i].desc);
        a.target = kDefs[i].target;
        a.value  = vals[i];
        a.got    = (a.value >= a.target);

        if (a.got)
            ++gotCount;

        items.append(a);
    }
    m_list->setItems(items);

    // ---- 上面那行字 ----
    m_heroVal->setText(QString("%1 / %2").arg(gotCount).arg(kDefCount));
    m_heroInfo->setText(QString("累计 %1 次　·　有记录 %2 天　·　最长连续 %3 天")
                        .arg(commaNum(total))
                        .arg(activeDays)
                        .arg(bestStreak));
}

// 只改字色，不动字号——字号是用 QFont 设的，往样式表里塞 font-size 会让
// "算宽度"和"画字"用两套字体（见 mainwindow.cpp 里标签栏那段注释）。
void AchievePage::applyTheme()
{
    const Theme &t = theme();

    m_hero->setStyleSheet(QString("#achHero { background: %1; border-radius: 10px; }")
                          .arg(t.card.name()));

    m_heroKey->setStyleSheet(QString("color: %1;").arg(t.textMuted.name()));
    m_heroVal->setStyleSheet(QString("color: %1;").arg(t.primary.name()));
    m_heroInfo->setStyleSheet(QString("color: %1;").arg(t.textMuted.name()));

    // 列表是自绘的，画的时候直接问 theme()，重画一遍就行
    m_list->update();
}
