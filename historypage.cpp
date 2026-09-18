#include "historypage.h"
#include "apptimewidgets.h"
#include "appweeks.h"
#include "keyheatwidget.h"
#include "theme.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

// "周三"这种。QDate::toString 的 ddd 走系统 locale，中文环境下没问题，
// 但手写一行更稳，也不依赖语言设置。
static QString weekdayText(const QDate &d)
{
    return QString("周") + QString("一二三四五六日").mid(d.dayOfWeek() - 1, 1);
}

// 日期条上七个格子之间的缝
static const int kCellGap = 6;

// 翻页按钮的样式。跟切页那排药丸一个路子：颜色进样式表，尺寸不进。
// 尺寸用 sizeHint() 量（见 setupWeekButton），理由和 navStyle 那段一样。
// 颜色从当前这套配色里取，所以换风格的时候这个函数要重新调一遍
// （见 HistoryPage::applyTheme）。
static QString weekBtnStyle()
{
    const Theme &t = theme();
    return QString("QPushButton {"
                   "  background: %1;"
                   "  color: %2;"
                   "  border: none;"
                   "  border-radius: 9px;"
                   "}"
                   "QPushButton:hover { background: %3; }"
                   "QPushButton:disabled { color: %4; background: %5; }")
           .arg(t.surface.name())
           .arg(t.textNormal.name())
           .arg(t.surfaceHover.name())
           .arg(t.textFaint.name())
           .arg(t.surfaceSoft.name());
}

static void setupWeekButton(QPushButton *b)
{
    b->setFocusPolicy(Qt::NoFocus);
    b->setCursor(Qt::PointingHandCursor);
    b->setStyleSheet(weekBtnStyle());

    QFont f = b->font();
    f.setPixelSize(14);
    b->setFont(f);

    const QSize hint = b->sizeHint();
    b->setMinimumSize(hint.width() + 36, hint.height() + 14);
}

// 小标题那行灰字。默认字号（9pt ≈ 12px）在高分屏上太小了，统一抬到 14px。
// 颜色跟着配色走，所以这儿是个函数、不是常量字符串。
static QString captionStyle()
{
    return QString("color: %1; font-size: 14px;").arg(theme().textMuted.name());
}

// ==================== 七天日期条 ====================

WeekBar::WeekBar(QWidget *parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::NoFocus);   // 钩子是全局的，界面上的东西都别抢焦点
    setCursor(Qt::PointingHandCursor);
}

void WeekBar::setWeek(const QDate &weekStart)
{
    if (m_weekStart == weekStart)
        return;
    m_weekStart = weekStart;
    update();
}

void WeekBar::setSelected(const QDate &d)
{
    if (m_selected == d)
        return;
    m_selected = d;
    update();
}

void WeekBar::setKeys(const QVector<quint64> &keys)
{
    if (m_keys == keys)
        return;
    m_keys = keys;
    update();
}

int WeekBar::cellAt(int x) const
{
    if (!m_weekStart.isValid() || width() <= 0)
        return -1;

    const double w = double(width() - 6 * kCellGap) / 7.0;
    for (int i = 0; i < 7; ++i)
    {
        const double left = i * (w + kCellGap);
        if (x >= left && x < left + w)
            return i;
    }
    return -1;
}

void WeekBar::mousePressEvent(QMouseEvent *event)
{
    const int i = cellAt(event->x());
    if (i < 0)
        return;

    const QDate d = m_weekStart.addDays(i);
    if (d > QDate::currentDate())
        return;      // 还没到的日子点了没用

    emit dateClicked(d);
}

void WeekBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (!m_weekStart.isValid() || width() <= 0)
        return;

    const QDate today = QDate::currentDate();
    const double w    = double(width() - 6 * kCellGap) / 7.0;
    const double h    = double(height());

    QFont f = font();

    for (int i = 0; i < 7; ++i)
    {
        const QDate  d        = m_weekStart.addDays(i);
        const QRectF cell(i * (w + kCellGap), 0, w, h);

        const bool selected = (d == m_selected);
        const bool isToday  = (d == today);
        const bool future   = (d > today);

        // 底色。选中 = 主色实心，还没到的日子 = 最浅，其余 = 中间那档。
        p.setPen(Qt::NoPen);
        if (selected)
            p.setBrush(theme().primary);
        else if (future)
            p.setBrush(theme().surfaceSoft);
        else
            p.setBrush(theme().surface);
        p.drawRoundedRect(cell, 8, 8);

        // 今天单独描一圈边。选中和今天是两件事，得能同时看出来。
        if (isToday && !selected)
        {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(theme().accent, 1.5));
            p.drawRoundedRect(cell.adjusted(0.75, 0.75, -0.75, -0.75), 8, 8);
        }

        const QColor mainColor = selected ? theme().onPrimary
                                          : (future ? theme().textFaint : theme().textStrong);
        const QColor subColor  = selected ? theme().onPrimarySoft
                                          : (future ? theme().textFaint : theme().textMuted);

        f.setPixelSize(13);
        p.setFont(f);
        p.setPen(subColor);
        p.drawText(QRectF(cell.left(), cell.top() + 8, cell.width(), 17),
                   Qt::AlignCenter, weekdayText(d));

        f.setPixelSize(17);
        p.setFont(f);
        p.setPen(mainColor);
        p.drawText(QRectF(cell.left(), cell.top() + 26, cell.width(), 22),
                   Qt::AlignCenter, d.toString("MM-dd"));

        // 还没到的日子不写次数——写了只会是个 0，反而让人以为那天没敲键盘。
        if (!future)
        {
            const quint64 k = (i < m_keys.size()) ? m_keys.at(i) : 0;

            f.setPixelSize(12);
            p.setFont(f);
            p.setPen(subColor);
            p.drawText(QRectF(cell.left(), cell.top() + 52, cell.width(), 15),
                       Qt::AlignCenter,
                       k > 0 ? QString("%1 次").arg(k) : QString("—"));
        }
    }
}

// ==================== 历史记录页 ====================

HistoryPage::HistoryPage(KeyboardHook *hook, AppTracker *tracker, QWidget *parent)
    : QWidget(parent)
    , m_hook(hook)
    , m_tracker(tracker)
    , m_btnPrev(nullptr)
    , m_btnNext(nullptr)
    , m_range(nullptr)
    , m_bar(nullptr)
    , m_capKeys(nullptr)
    , m_capTime(nullptr)
    , m_heat(nullptr)
    , m_line(nullptr)
    , m_rank(nullptr)
    , m_archive(false)
    , m_paintedKeys(0)
    , m_paintedActive(0)
{
    // ---------------- 顶上：翻周 + 七天日期条 ----------------
    m_btnPrev = new QPushButton("‹ 上一周", this);
    m_btnNext = new QPushButton("下一周 ›", this);
    setupWeekButton(m_btnPrev);
    setupWeekButton(m_btnNext);

    m_range = new QLabel(this);
    m_range->setAlignment(Qt::AlignCenter);
    m_range->setStyleSheet(captionStyle());

    m_bar = new WeekBar(this);
    m_bar->setFixedHeight(76);   // 三行字（周几 / 日期 / 次数），矮了会挤在一起

    QHBoxLayout *head = new QHBoxLayout;
    head->setSpacing(10);
    head->addWidget(m_btnPrev);
    head->addWidget(m_range, 1);   // 区间文字居中，把两个按钮顶到两头
    head->addWidget(m_btnNext);

    // ---------------- 下面：那天的两块内容 ----------------
    // 那天的统计不单占一行——单独一行在窄窗口下会折行，
    // 而且会把热力图和时间线挤矮。挂到各自的小标题上，信息一点没少。
    m_capKeys = new QLabel("键盘热力图", this);
    m_capTime = new QLabel("使用时间", this);
    m_capKeys->setStyleSheet(captionStyle());
    m_capTime->setStyleSheet(captionStyle());

    m_heat = new KeyHeatWidget(this);

    m_line = new TimeLineWidget(this);
    m_line->setMinimumHeight(90);

    m_rank = new RankWidget(this);
    m_rank->setMaxRows(4);      // 上面还压着一张热力图，这边少画几行
    m_rank->setEmptyText("这一天没有时长记录");

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(8);
    root->addLayout(head);
    root->addWidget(m_bar);
    root->addWidget(m_capKeys);
    root->addWidget(m_heat, 4);   // 键盘是重点。它受高度限制最明显（宽高比 3:1），
    root->addWidget(m_capTime);   // 多给它一点高度，键帽能大一圈。
    root->addWidget(m_line, 2);
    root->addWidget(m_rank);      // 排行条自己撑高度，不参与拉伸

    connect(m_bar,     &WeekBar::dateClicked, this, &HistoryPage::onDateClicked);
    connect(m_btnPrev, &QPushButton::clicked, this, &HistoryPage::onPrevWeek);
    connect(m_btnNext, &QPushButton::clicked, this, &HistoryPage::onNextWeek);

    // 一开始就看今天所在的这一周
    m_week     = weekStart(QDate::currentDate());
    m_selected = QDate::currentDate();
    m_curWeek  = m_week;

    refresh();
}

// 换了配色之后，把这一页上"颜色写在样式表里"的东西重设一遍。
// 自绘的那几块（日期条、热力图、时间线）不用管——它们画的时候直接去问 theme()，
// 外面调一次 update() 就重画了。
void HistoryPage::applyTheme()
{
    // 只重设样式表，不重跑 setupWeekButton——那个还会按 sizeHint 重设最小尺寸，
    // 而这一页这会儿可能正被 QStackedWidget 藏着，sizeHint 未必准。
    // 换配色不改字体，尺寸本来也不该动。
    m_btnPrev->setStyleSheet(weekBtnStyle());
    m_btnNext->setStyleSheet(weekBtnStyle());
    m_range->setStyleSheet(captionStyle());
    m_capKeys->setStyleSheet(captionStyle());
    m_capTime->setStyleSheet(captionStyle());
}

void HistoryPage::onDateClicked(const QDate &d)
{
    m_selected    = d;
    m_paintedDate = QDate();   // 缓存作废，强制重画
    refresh();
}

// 从年度页点某一天跳过来。
//
// 跟 onDateClicked 的区别：那个只换"看哪天"，前提是周已经对了；这个连周一起换，
// 因为年度页上点的那天可能在任何一周。
//
// 这里不自己去判断"要不要读磁盘"——把 m_archive 清掉，refresh() 里那段
// "看的不是本周就去读文件"的逻辑自然会接管。读盘的条件只有那一处，
// 两边各判一次迟早会走岔。
void HistoryPage::showDate(const QDate &d)
{
    if (!d.isValid())
        return;

    m_week        = weekStart(d);
    m_selected    = d;
    m_archive     = false;
    m_archWeek    = QDate();
    m_paintedDate = QDate();
    refresh();
}

void HistoryPage::onPrevWeek()
{
    gotoWeek(m_week.addDays(-7));
}

void HistoryPage::onNextWeek()
{
    gotoWeek(m_week.addDays(7));
}

void HistoryPage::gotoWeek(const QDate &ws)
{
    // 星期几尽量不动：从周三翻到上一周，看的还是周三。
    // 万一那天还没到（只有当前这一周会这样），就退到今天。
    const int dow = m_selected.isValid() ? m_selected.dayOfWeek()
                                         : QDate::currentDate().dayOfWeek();

    m_week     = ws;
    m_selected = ws.addDays(dow - 1);

    const QDate today = QDate::currentDate();
    if (m_selected > today)
        m_selected = today;

    m_paintedDate = QDate();
    refresh();
}

void HistoryPage::loadArchive()
{
    // 旧周不在内存里，只能去磁盘上读。两个文件各管一块数据。
    KeyboardHook::readFile(m_hook->weekFilePath(m_week), m_archKeys);
    AppTracker::readFile(m_tracker->weekFilePath(m_week), m_archApps);

    m_archWeek = m_week;
    m_archive  = true;

    m_paintedDate = QDate();   // 换了一周，下面画的图跟着换，缓存作废
}

void HistoryPage::updateHeader()
{
    m_bar->setWeek(m_week);
    m_bar->setSelected(m_selected);

    // 日期条底下那排次数：当前这一周的数字一直在涨，得跟着刷。
    QVector<quint64> keys;
    keys.reserve(7);
    for (int i = 0; i < 7; ++i)
        keys.append(keysOf(m_week.addDays(i)));
    m_bar->setKeys(keys);

    const QDate   curWeek = weekStart(QDate::currentDate());
    const QString range   = QString("%1 ~ %2")
                            .arg(m_week.toString("yyyy-MM-dd"))
                            .arg(m_week.addDays(6).toString("MM-dd"));

    m_range->setText(m_week == curWeek ? range + "　·　本周" : range);

    // 已经是本周了就没有"下一周"可去——未来还没发生，自然也没有数据
    m_btnNext->setEnabled(m_week < curWeek);
}

void HistoryPage::refresh()
{
    const QDate curWeek = weekStart(QDate::currentDate());

    // 跨周了。本来在看当前这一周的话，就跟着跳到新的一周；
    // 正在翻旧周就别动，别把人正看着的页面抢走。
    if (curWeek != m_curWeek)
    {
        if (m_week == m_curWeek)
        {
            m_week        = curWeek;
            m_selected    = QDate::currentDate();
            m_paintedDate = QDate();
        }
        m_curWeek = curWeek;
    }

    if (m_week != curWeek)
    {
        // 翻到旧周：没读过、或者读的不是这一周，就去读一次
        if (!m_archive || m_archWeek != m_week)
            loadArchive();
    }
    else if (m_archive)
    {
        // 回到当前这一周了，把旧周那份丢掉，改回走内存
        m_archive  = false;
        m_archWeek = QDate();
        m_archKeys.clear();
        m_archApps.clear();
    }

    updateHeader();

    // 下面那几张图：选中那天的数据没变就别重画了。
    // 看的要是今天，数据每秒都在涨，会照常刷。
    const quint64 keys   = keysOf(m_selected);
    const quint64 active = activeOf(m_selected);
    if (m_selected == m_paintedDate && keys == m_paintedKeys && active == m_paintedActive)
        return;

    paintDate(m_selected);
}

void HistoryPage::paintDate(const QDate &d)
{
    const DayCounts counts = countsOf(d);
    m_heat->setCounts(counts);

    const AppMap apps = appsOf(d);

    // 时间线和排行条共用同一份排序，不然同一个程序在两个图里会是两个颜色
    const QStringList order = buildAppOrder(apps);
    m_line->setData(hoursOf(d), order);
    m_rank->setData(apps, order);

    // 一整天一条记录都没有的时候，时间线自己会写一句"这一天没有时长记录"。
    // 排行条这时候整个收起来——两边各写一句一样的话，重复得很蠢。
    m_rank->setVisible(!apps.isEmpty());

    const quint64 keys   = keysOf(d);
    const quint64 active = activeOf(d);
    const quint64 idle   = idleOf(d);

    // 那天按得最多的几个键
    QVector<QPair<quint64, int> > top;
    for (int vk = 0; vk < counts.size(); ++vk)
    {
        if (counts.at(vk) > 0)
            top.append(qMakePair(counts.at(vk), vk));
    }
    std::sort(top.begin(), top.end(), qGreater<QPair<quint64, int> >());

    QString   topText;
    const int n = qMin(5, top.size());
    for (int i = 0; i < n; ++i)
    {
        if (i > 0)
            topText += "　";
        topText += QString("%1 %2").arg(idxName(top.at(i).second)).arg(top.at(i).first);
    }

    // "最常按"挂在热力图的标题行上
    m_capKeys->setText(topText.isEmpty()
                       ? QString("键盘热力图")
                       : QString("键盘热力图　·　最常按 %1").arg(topText));

    m_capTime->setText((active == 0 && idle == 0)
                       ? QString("使用时间")
                       : QString("使用时间　·　活跃 %1　·　空闲 %2")
                         .arg(formatDuration(active))
                         .arg(formatDuration(idle)));

    m_paintedDate   = d;
    m_paintedKeys   = keys;
    m_paintedActive = active;
}

// ---------------- 取数据 ----------------
// 看的是当前这一周就走内存（还在记，数字一直在动），
// 看的是旧周就走从磁盘读回来的那一份。下面这几个函数是唯一的岔路口。

DayCounts HistoryPage::countsOf(const QDate &d) const
{
    if (m_archive)
        return m_archKeys.value(d, DayCounts(kCountSize, 0));
    return m_hook->dayCounts(d);
}

QVector<AppMap> HistoryPage::hoursOf(const QDate &d) const
{
    if (m_archive)
        return m_archApps.value(d, QVector<AppMap>(kHoursPerDay));
    return m_tracker->dayHours(d);
}

AppMap HistoryPage::appsOf(const QDate &d) const
{
    if (m_archive)
    {
        // 文件里存的是按小时的分布，看整天得自己加起来
        DayHourMap::const_iterator it = m_archApps.constFind(d);
        return (it == m_archApps.constEnd()) ? AppMap() : sumHours(it.value());
    }
    return m_tracker->dayApps(d);
}

quint64 HistoryPage::keysOf(const QDate &d) const
{
    if (!m_archive)
        return m_hook->dayTotal(d);

    DayCountMap::const_iterator it = m_archKeys.constFind(d);
    if (it == m_archKeys.constEnd())
        return 0;

    quint64 s = 0;
    const DayCounts &v = it.value();
    for (int i = 0; i < v.size(); ++i)
        s += v.at(i);
    return s;
}

quint64 HistoryPage::activeOf(const QDate &d) const
{
    if (!m_archive)
        return m_tracker->dayActive(d);

    const AppMap apps = appsOf(d);
    quint64 s = 0;
    for (AppMap::const_iterator a = apps.constBegin(); a != apps.constEnd(); ++a)
    {
        if (a.key() != AppTracker::idleName())
            s += a.value();
    }
    return s;
}

quint64 HistoryPage::idleOf(const QDate &d) const
{
    if (!m_archive)
        return m_tracker->dayIdle(d);

    return appsOf(d).value(AppTracker::idleName());
}
