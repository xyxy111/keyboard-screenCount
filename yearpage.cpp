#include "yearpage.h"
#include "appweeks.h"
#include "keyboardhook.h"
#include "theme.h"

#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>

namespace {

// ---- 贡献图的几何 ----
// paintEvent / dateAtPos / naturalHeight 三处都要用，所以提到这儿来。
// 这三处要是走岔了，画出来的格子跟点得到的位置就不是一回事了。
const double kMargin  = 16.0;   // 四周留白
const double kGutterW = 36.0;   // 左边写"周一/周三/周五"那一竖条
const double kTopH    = 22.0;   // 上面写月份那一横条
const double kBottomH = 26.0;   // 底下那条"少 → 多"的图例

// 一格多大。宽高两边都试，取小的那个——格子是方的，塞不下就缩小。
double cellSize(double w, double h, int cols)
{
    return qMin((w - 2 * kMargin - kGutterW) / cols,
                (h - 2 * kMargin - kTopH - kBottomH) / 7.0);
}

// 1234567 -> "1,234,567"。界面上一串六七位的数字不隔开根本读不出来。
QString commaNum(quint64 v)
{
    const QString s = QString::number(v);
    QString out;
    for (int i = 0; i < s.size(); ++i)
    {
        if (i > 0 && (s.size() - i) % 3 == 0)
            out += ',';
        out += s.at(i);
    }
    return out;
}

QString captionStyle()
{
    return QString("color: %1; font-size: 14px;").arg(theme().textMuted.name());
}

// 柱状图上面那个数值。上了万就写成"12.3万"——柱子只有几十像素宽，
// 写全 "123,456" 会挤成一团。
QString shortNum(quint64 v)
{
    if (v >= 10000)
        return QString("%1万").arg(v / 10000.0, 0, 'f', v >= 100000 ? 0 : 1);
    return commaNum(v);
}

// 图上画的是哪一年、那年是不是今年。跨年的时候下面那行文字要说清楚，
// 不然"今年"两个字在明年打开就成了假的。
bool isCurrentYear(int y)
{
    return y == QDate::currentDate().year();
}

}  // namespace

// ==================== 年度贡献图 ====================

YearHeatWidget::YearHeatWidget(QWidget *parent)
    : QWidget(parent)
    , m_year(QDate::currentDate().year())
    , m_q1(0)
    , m_q2(0)
    , m_q3(0)
    , m_max(0)
{
    setMouseTracking(true);   // 不按键也要收到 move，才做得出悬停高亮
    setCursor(Qt::PointingHandCursor);
}

// 这个控件"本来该多高"。53 列要塞得下，格子多大是由宽度定的，高度跟着就定了。
//
// 页面剩下的竖向空间不会自动变成"更大的格子"——格子受宽度限制，只能是那么大。
// 所以高度得自己按内容算，不然多出来的空间会把图撑开：图挤在最上面，
// 底下那条图例飘在半空，再往下全是一片白。
int YearHeatWidget::naturalHeight(int w) const
{
    const int cols = columnCount();
    if (cols <= 0)
        return 150;

    const double availW = w - 2 * kMargin - kGutterW;
    if (availW <= 20)
        return 150;

    const double cell = availW / cols;
    return qMax(150, int(2 * kMargin + kTopH + kBottomH + cell * 7.0 + 0.5));
}

void YearHeatWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);

    // ★ 只在真的不一样时才设。setFixedHeight 会再触发一次 resize，要是条件
    //   写松了就成了"量出来 -> 写回去 -> 下次量到更大"的正反馈，控件会一路长下去
    //   （缩小面板上踩过一模一样的坑）。这里的目标高度只跟宽度有关，
    //   宽度没变就不会再来一次，收敛。
    const int want = naturalHeight(width());
    if (height() != want)
        setFixedHeight(want);
}

void YearHeatWidget::setYear(int year)
{
    m_year = year;
    update();
}

void YearHeatWidget::setCounts(const QMap<QDate, quint64> &counts)
{
    m_counts = counts;

    // 先收集"有记录的那些天"，再按四分位切档。
    // 用四分位而不是"除以最大值"：绝大多数人的日产量都挤在中间一小段，
    // 按最大值线性分档的话，除了最高那几天，其余格子会是一个颜色，图就白画了。
    QVector<quint64> vals;
    m_max = 0;
    for (QMap<QDate, quint64>::const_iterator it = counts.constBegin(); it != counts.constEnd(); ++it)
    {
        if (it.value() == 0)
            continue;
        vals.append(it.value());
        if (it.value() > m_max)
            m_max = it.value();
    }

    std::sort(vals.begin(), vals.end());

    if (vals.size() >= 8)
    {
        m_q1 = vals.at(vals.size() / 4);
        m_q2 = vals.at(vals.size() / 2);
        m_q3 = vals.at(vals.size() * 3 / 4);
    }
    else
    {
        // 刚开始用、有记录的日子还很少，四个阈值会全挤在一起，
        // 这时候退回按最大值分，至少深浅是拉开的。
        m_q1 = m_max / 4;
        m_q2 = m_max / 2;
        m_q3 = m_max * 3 / 4;
    }
    if (m_q1 == 0) m_q1 = 1;
    if (m_q2 < m_q1) m_q2 = m_q1;
    if (m_q3 < m_q2) m_q3 = m_q2;

    update();
}

QDate YearHeatWidget::gridStart() const
{
    // 从"1 月 1 日所在那一周的周一"开始，这样每一列都完整对应周一到周日，
    // 跟 GitHub 那张图一样。年初那几天可能落在去年的最后一列里，不用管，
    // 画的时候按年份跳过就行。
    return weekStart(QDate(m_year, 1, 1));
}

int YearHeatWidget::columnCount() const
{
    const QDate last = weekEnd(QDate(m_year, 12, 31));
    return (gridStart().daysTo(last) + 1) / 7;
}

QDate YearHeatWidget::dateAt(int col, int row) const
{
    return gridStart().addDays(col * 7 + row);
}

QDate YearHeatWidget::dateAtPos(const QPoint &p) const
{
    const int cols = columnCount();
    if (cols <= 0)
        return QDate();

    const double availW = width() - 2 * kMargin - kGutterW;
    const double availH = height() - 2 * kMargin - kTopH - kBottomH;
    if (availW <= 20 || availH <= 20)
        return QDate();

    const double cell = cellSize(width(), height(), cols);
    const double ox   = kMargin + kGutterW + (availW - cols * cell) / 2.0;
    const double oy   = kMargin + kTopH;

    const int col = int((p.x() - ox) / cell);
    const int row = int((p.y() - oy) / cell);
    if (col < 0 || col >= cols || row < 0 || row >= 7)
        return QDate();

    const QDate d = dateAt(col, row);
    if (d.year() != m_year)
        return QDate();   // 网格两头会探出去年 / 明年的几天
    if (d > QDate::currentDate())
        return QDate();   // 还没到的日子点不动，鼠标划过去也不弹提示
    return d;
}

void YearHeatWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const int cols = columnCount();
    if (cols <= 0)
        return;

    const double availW = width() - 2 * kMargin - kGutterW;
    const double availH = height() - 2 * kMargin - kTopH - kBottomH;
    if (availW <= 20 || availH <= 20)
        return;

    const double cell = cellSize(width(), height(), cols);
    const double gap  = qMax(2.0, cell * 0.2);
    const double box  = cell - gap;
    const double ox   = kMargin + kGutterW + (availW - cols * cell) / 2.0;
    const double oy   = kMargin + kTopH;
    const double rad  = qMax(2.0, box * 0.25);

    // ---- 左边的星期标签 ----
    QFont lf = font();
    lf.setPixelSize(qBound(10, int(cell * 0.62), 13));
    p.setFont(lf);
    p.setPen(theme().textMuted);

    const char *rowName[7] = { "周一", "", "周三", "", "周五", "", "" };
    for (int r = 0; r < 7; ++r)
    {
        if (rowName[r][0] == '\0')
            continue;
        p.drawText(QRectF(kMargin, oy + r * cell, kGutterW - 6, cell),
                   Qt::AlignRight | Qt::AlignVCenter, QString::fromUtf8(rowName[r]));
    }

    // ---- 上面那排月份 ----
    int lastMonthX = -1000;
    for (int c = 0; c < cols; ++c)
    {
        // 这一列的 7 天里只要有 1 号，就把这个月标在这一列上
        QDate first;
        for (int r = 0; r < 7; ++r)
        {
            const QDate dd = dateAt(c, r);
            if (dd.day() == 1 && dd.year() == m_year)
            {
                first = dd;
                break;
            }
        }
        if (!first.isValid())
            continue;

        const double x = ox + c * cell;
        // 离上一个标签太近就不画了，不然"3月4月"会叠在一起
        if (x - lastMonthX < cell * 2.4)
            continue;
        lastMonthX = x;

        p.drawText(QRectF(x - 6, kMargin - 4, cell * 4, kTopH),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QString("%1月").arg(first.month()));
    }

    // ---- 格子 ----
    p.setPen(Qt::NoPen);
    for (int c = 0; c < cols; ++c)
    {
        for (int r = 0; r < 7; ++r)
        {
            const QDate d = dateAt(c, r);
            if (d.year() != m_year)
                continue;   // 网格两头会探出去年 / 明年的几天，不画

            const quint64 n = m_counts.value(d, 0);

            // 分档。0 次是一块中性浅灰，跟"敲得少"要区分开——
            // 用最浅那档热力色的话，没碰电脑的日子会看着像"敲了一点"。
            int lvl = 0;
            if (n > 0)
            {
                if (n <= m_q1)      lvl = 1;
                else if (n <= m_q2) lvl = 2;
                else if (n <= m_q3) lvl = 3;
                else                lvl = 4;
            }

            const QColor bg = (lvl == 0) ? theme().track : theme().heat[lvl - 1];

            const QRectF box_rect(ox + c * cell + gap * 0.5,
                                  oy + r * cell + gap * 0.5,
                                  box, box);
            p.setPen(Qt::NoPen);
            p.setBrush(bg);
            p.drawRoundedRect(box_rect, rad, rad);

            // 悬停的那一格描一圈，方便看清鼠标指在哪天
            if (d == m_hover)
            {
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(theme().textStrong, 1.5));
                p.drawRoundedRect(box_rect.adjusted(-1, -1, 1, 1), rad, rad);
            }
        }
    }

    // ---- 右下角那条"少 → 多"的图例 ----
    // 贴着自己下边缘画。控件高度已经按内容收好了（见 naturalHeight），
    // 所以它就落在网格下面一点点，不会飘在半空。
    const double lgBox = qMax(9.0, qMin(box, 13.0));
    const double lgY   = height() - kMargin - lgBox;
    double       lgX   = width() - kMargin - (lgBox + 3) * 5 - 66;

    p.setPen(theme().textMuted);
    p.setFont(lf);
    p.drawText(QRectF(lgX - 30, lgY - 3, 26, lgBox + 6),
               Qt::AlignRight | Qt::AlignVCenter, QString("少"));

    p.setPen(Qt::NoPen);
    for (int i = 0; i < 5; ++i)
    {
        p.setBrush(i == 0 ? theme().track : theme().heat[i - 1]);
        p.drawRoundedRect(QRectF(lgX + i * (lgBox + 3), lgY, lgBox, lgBox), 2, 2);
    }

    p.setPen(theme().textMuted);
    p.drawText(QRectF(lgX + 5 * (lgBox + 3) + 4, lgY - 3, 40, lgBox + 6),
               Qt::AlignLeft | Qt::AlignVCenter, QString("多"));
}

void YearHeatWidget::mousePressEvent(QMouseEvent *event)
{
    const QDate d = dateAtPos(event->pos());
    if (d.isValid())
        emit dayClicked(d);
}

void YearHeatWidget::mouseMoveEvent(QMouseEvent *event)
{
    const QDate d = dateAtPos(event->pos());
    if (d == m_hover)
        return;

    m_hover = d;
    if (d.isValid())
    {
        const quint64 n = m_counts.value(d, 0);
        QToolTip::showText(event->globalPos(),
                           QString("%1　%2 次")
                           .arg(d.toString("yyyy-MM-dd"))
                           .arg(n == 0 ? QString("没有记录") : commaNum(n)),
                           this);
    }
    else
    {
        QToolTip::hideText();
    }
    update();
}

void YearHeatWidget::leaveEvent(QEvent *)
{
    if (!m_hover.isValid())
        return;
    m_hover = QDate();
    update();
}

// ==================== 成就徽章 ====================

BadgeRow::BadgeRow(QWidget *parent)
    : QWidget(parent)
{
    QFont f = font();
    f.setPixelSize(13);
    setFont(f);

    // 一行药丸的高度是固定的，宽度交给布局去给
    setFixedHeight(28);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void BadgeRow::setBadges(const QVector<QPair<QString, bool> > &badges)
{
    m_badges = badges;
    update();
}

void BadgeRow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QFontMetrics fm(font());
    const double padX = 12.0;
    const double h    = height() - 4.0;
    const double y    = 2.0;

    double x = 0;
    for (int i = 0; i < m_badges.size(); ++i)
    {
        const QString text = m_badges.at(i).first;
        const bool    got  = m_badges.at(i).second;

        const double w = fm.horizontalAdvance(text) + padX * 2;
        if (x + w > width() && x > 0)
            break;   // 放不下就不画了，宁可少画两个也别画到窗口外面去

        const QRectF r(x, y, w, h);

        p.setPen(Qt::NoPen);
        p.setBrush(got ? theme().primary : theme().surface);
        p.drawRoundedRect(r, h / 2, h / 2);

        p.setPen(got ? theme().onPrimary : theme().textFaint);
        p.drawText(r, Qt::AlignCenter, text);

        x += w + 8;
    }
}

// ==================== 月度柱状图 ====================

MonthBars::MonthBars(QWidget *parent)
    : QWidget(parent)
    , m_highlight(-1)
{
    m_months = QVector<quint64>(12, 0);

    QFont f = font();
    f.setPixelSize(12);
    setFont(f);

    // ★ 高度要"能长"：贡献图的高度是按宽度算死的（53 列塞得下就行），
    //   页面剩下的竖向空间没别的地方去，全落到这儿最合适——不然底下空一大片。
    //   给个下限，别让它被压扁；上限也留着，免得窗口拉得老高时柱子细得像筷子。
    //   （当初写成 setFixedHeight 是因为末尾有个 addStretch(1) 把多余高度全吃了，
    //     那是"弹性项互相抢"的问题，现在把那个 stretch 撤了就行。）
    setMinimumHeight(220);
    setMaximumHeight(560);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void MonthBars::setData(const QVector<quint64> &months, int highlightMonth)
{
    m_months    = months;
    m_highlight = highlightMonth;
    update();
}

void MonthBars::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (m_months.size() != 12)
        return;

    quint64 mx = 0;
    for (int i = 0; i < 12; ++i)
        mx = qMax(mx, m_months.at(i));
    if (mx == 0)
    {
        p.setPen(theme().textMuted);
        p.drawText(rect(), Qt::AlignCenter, QString("这一年还没有记录"));
        return;
    }

    const QFontMetrics fm(font());
    const double topH    = 20.0;   // 上面写数值那一行
    const double labelH  = 20.0;   // 底下写"1月"那一行
    const double barArea = height() - topH - labelH;
    const double slot    = double(width()) / 12.0;
    // 柱子宽度跟高度也挂一点钩：控件被拉高之后还按 56 像素封顶的话，
    // 十二根细高条立在那儿像筷子。取"槽宽的 0.62"和"高度的 0.18"里小的那个。
    const double barW    = qMin(slot * 0.62, qMax(40.0, height() * 0.18));
    const double rad     = qMin(6.0, barW * 0.18);

    for (int i = 0; i < 12; ++i)
    {
        const double cx = i * slot + slot / 2.0;
        const double x  = cx - barW / 2.0;

        const quint64 v = m_months.at(i);
        // 有记录的那几个月至少给 3 像素高，不然"只有一天"的月份看着像没有
        const double h = (v == 0) ? 0.0
                                  : qMax(3.0, barArea * double(v) / double(mx));

        if (h > 0)
        {
            const bool hot = (i + 1 == m_highlight);
            p.setPen(Qt::NoPen);
            p.setBrush(hot ? theme().primary : theme().heat[2]);
            p.drawRoundedRect(QRectF(x, topH + barArea - h, barW, h), rad, rad);
        }
        else
        {
            // 这个月一次都没有：画一小截灰条，免得那一列看着像漏了
            p.setPen(Qt::NoPen);
            p.setBrush(theme().track);
            p.drawRoundedRect(QRectF(x, topH + barArea - 3.0, barW, 3.0), 1.5, 1.5);
        }

        // 数值写在柱顶。0 的月份不写，写了只是满屏的 0。
        if (v > 0)
        {
            p.setPen(i + 1 == m_highlight ? theme().primary : theme().textMuted);
            p.drawText(QRectF(cx - slot / 2.0, topH + barArea - h - 18.0, slot, 16.0),
                       Qt::AlignCenter, shortNum(v));
        }

        // 月份写在底下
        p.setPen(i + 1 == m_highlight ? theme().primary : theme().textMuted);
        p.drawText(QRectF(cx - slot / 2.0, height() - labelH, slot, labelH),
                   Qt::AlignCenter, QString("%1月").arg(i + 1));
    }
}

// ==================== 年度页 ====================

YearPage::YearPage(KeyboardHook *hook, QWidget *parent)
    : QWidget(parent)
    , m_hook(hook)
    , m_heat(nullptr)
    , m_months(nullptr)
    , m_stats(nullptr)
    , m_capMonths(nullptr)
    , m_caption(nullptr)
    , m_badges(nullptr)
    , m_year(QDate::currentDate().year())
    , m_loaded(false)
    , m_total(0)
    , m_max(0)
    , m_activeDays(0)
    , m_streak(0)
    , m_bestStreak(0)
{
    m_stats = new QLabel(this);
    m_stats->setWordWrap(true);
    QFont statsFont = m_stats->font();
    statsFont.setPixelSize(14);
    m_stats->setFont(statsFont);

    m_heat = new YearHeatWidget(this);
    m_heat->setYear(m_year);

    m_capMonths = new QLabel("每月总量", this);
    m_capMonths->setStyleSheet(captionStyle());

    m_months = new MonthBars(this);

    m_caption = new QLabel("今年成就", this);
    m_caption->setStyleSheet(captionStyle());

    m_badges = new BadgeRow(this);

    QHBoxLayout *badgeRow = new QHBoxLayout;
    badgeRow->setSpacing(12);
    badgeRow->addWidget(m_caption);
    badgeRow->addWidget(m_badges, 1);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);
    root->addWidget(m_stats);
    root->addWidget(m_heat);          // 高度它自己按宽度算，别给它 stretch
    root->addWidget(m_capMonths);
    // ★ 这个 1 是"把剩下的竖向空间全给月度柱状图"。别在末尾再加 addStretch：
    //   两个弹性项一起抢的话，多余高度会被末尾那个吃光，柱子纹丝不动。
    root->addWidget(m_months, 1);
    root->addLayout(badgeRow);

    connect(m_heat, &YearHeatWidget::dayClicked, this, &YearPage::onDayClicked);

    applyTheme();
    reload();
}

void YearPage::applyTheme()
{
    m_stats->setStyleSheet(QString("color: %1;").arg(theme().textStrong.name()));
    m_caption->setStyleSheet(captionStyle());
    m_capMonths->setStyleSheet(captionStyle());
}

void YearPage::onDayClicked(const QDate &d)
{
    if (d.isValid())
        emit dayActivated(d);
}

// 把今年每一周的文件都读一遍。五十几个小文件，切页的时候读一次没问题；
// 放进每秒的定时器里就不行了，所以 refresh() 不碰磁盘。
void YearPage::reload()
{
    m_year = QDate::currentDate().year();
    m_heat->setYear(m_year);

    m_counts.clear();

    const QDate curWeek = weekStart(QDate::currentDate());
    const QDate lastDay(m_year, 12, 31);

    for (QDate d(m_year, 1, 1); d <= lastDay; d = weekStart(d).addDays(7))
    {
        const QDate ws = weekStart(d);

        if (ws == curWeek)
        {
            // 当前这一周在内存里，直接问钩子——这样今天的数据是实时的
            for (int i = 0; i < 7; ++i)
            {
                const QDate day = ws.addDays(i);
                if (day.year() == m_year)
                    m_counts.insert(day, m_hook->dayTotal(day));
            }
        }
        else if (ws < curWeek)
        {
            DayCountMap map;
            if (KeyboardHook::readFile(m_hook->weekFilePath(ws), map))
            {
                for (DayCountMap::const_iterator it = map.constBegin(); it != map.constEnd(); ++it)
                {
                    if (it.key().year() != m_year)
                        continue;
                    quint64 s = 0;
                    for (int k = 0; k < it.value().size(); ++k)
                        s += it.value().at(k);
                    m_counts.insert(it.key(), s);
                }
            }
        }
        // ws > curWeek 是未来，磁盘上不可能有，跳过
    }

    m_loaded = true;
    m_heat->setCounts(m_counts);
    updateStats();
}

// 每秒叫一次。只更新"当前这一周"那几天（数据一直在涨），不读磁盘。
void YearPage::refresh()
{
    const QDate curWeek = weekStart(QDate::currentDate());

    // 跨年了，整年数据得重来（元旦那天开着程序不关就会碰上）
    if (QDate::currentDate().year() != m_year)
    {
        reload();
        return;
    }

    if (m_loaded)
    {
        bool changed = false;
        for (int i = 0; i < 7; ++i)
        {
            const QDate day = curWeek.addDays(i);
            if (day.year() != m_year)
                continue;

            const quint64 n = m_hook->dayTotal(day);
            if (m_counts.value(day, 0) != n)
            {
                m_counts.insert(day, n);
                changed = true;
            }
        }
        if (changed)
        {
            m_heat->setCounts(m_counts);
            updateStats();
        }
    }
    else
    {
        reload();
    }
}

void YearPage::updateStats()
{
    const QDate today = QDate::currentDate();
    const QDate lastDay(m_year, 12, 31);

    m_total      = 0;
    m_max        = 0;
    m_activeDays = 0;
    m_maxDay     = QDate();
    m_bestStreak = 0;

    int run = 0;
    for (QDate d(m_year, 1, 1); d <= lastDay; d = d.addDays(1))
    {
        const quint64 n = m_counts.value(d, 0);

        m_total += n;
        if (n > 0)
        {
            ++m_activeDays;
            ++run;
            if (run > m_bestStreak)
                m_bestStreak = run;
        }
        else
        {
            run = 0;
        }

        if (n > m_max)
        {
            m_max    = n;
            m_maxDay = d;
        }
    }

    // 当前连着记了几天。今天还没敲键盘不算断——这一天还没过完。
    m_streak = 0;
    QDate back = today;
    if (m_counts.value(back, 0) == 0)
        back = back.addDays(-1);
    while (back.year() == m_year && m_counts.value(back, 0) > 0)
    {
        ++m_streak;
        back = back.addDays(-1);
    }

    // ---- 每月总量 ----
    QVector<quint64> months(12, 0);
    for (QDate d(m_year, 1, 1); d <= lastDay; d = d.addDays(1))
        months[d.month() - 1] += m_counts.value(d, 0);
    m_months->setData(months, isCurrentYear(m_year) ? QDate::currentDate().month() : -1);

    // ---- 上面那行数字 ----
    QString line = QString("%1 年").arg(m_year);
    line += QString("　·　%1 %2 次").arg(isCurrentYear(m_year) ? "今年" : "全年").arg(commaNum(m_total));
    line += QString("　·　有记录 %1 天").arg(m_activeDays);
    if (m_activeDays > 0)
        line += QString("　·　日均 %1 次").arg(commaNum(m_total / quint64(m_activeDays)));
    if (m_maxDay.isValid())
        line += QString("　·　最活跃 %1（%2 次）").arg(m_maxDay.toString("MM-dd")).arg(commaNum(m_max));
    line += QString("　·　连续 %1 天（最长 %2 天）").arg(m_streak).arg(m_bestStreak);
    m_stats->setText(line);

    // ---- 成就 ----
    QVector<QPair<QString, bool> > badges;
    badges.append(qMakePair(QString("累计 1 万"),   m_total >= 10000));
    badges.append(qMakePair(QString("累计 10 万"),  m_total >= 100000));
    badges.append(qMakePair(QString("累计 100 万"), m_total >= 1000000));
    badges.append(qMakePair(QString("单日破万"),    m_max >= 10000));
    badges.append(qMakePair(QString("连续 7 天"),   m_bestStreak >= 7));
    badges.append(qMakePair(QString("连续 30 天"),  m_bestStreak >= 30));
    m_badges->setBadges(badges);
}
