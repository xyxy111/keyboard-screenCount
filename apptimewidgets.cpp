#include "apptimewidgets.h"

#include <QFont>
#include <QPaintEvent>
#include <QPainter>
#include <algorithm>

// ==================== 公用的几件小事 ====================

// 每个程序一个颜色。这里是一套偏灰的彩色，放在浅色底上不刺眼，
// 彼此之间也分得开。空闲不占这里的名额，固定用灰色。
static const int kPaletteSize = 10;

static QColor paletteColor(int i)
{
    static const QColor c[kPaletteSize] = {
        QColor(0xA8, 0x40, 0x1A),   // 深棕红
        QColor(0xE2, 0x70, 0x4A),   // 橙
        QColor(0xD9, 0xA4, 0x41),   // 琥珀
        QColor(0x8A, 0x9A, 0x5B),   // 橄榄
        QColor(0x6F, 0x9E, 0x8E),   // 灰绿
        QColor(0x5B, 0x8C, 0xA8),   // 钢蓝
        QColor(0x8A, 0x7C, 0xA8),   // 灰紫
        QColor(0xC9, 0x7B, 0x8E),   // 灰玫瑰
        QColor(0xB0, 0xA1, 0x8C),   // 暖灰
        QColor(0x7A, 0x6E, 0x5D)    // 深暖灰
    };
    return c[qBound(0, i, kPaletteSize - 1)];
}

// 按"这个程序在排行榜里排第几"来发颜色。排在越前面颜色越固定，
// 这样同一张图里不会有两个程序撞色。
static QColor colorOf(const QString &name, const QStringList &order)
{
    if (name == AppTracker::idleName())
        return QColor(0xDC, 0xD6, 0xD0);

    int idx = 0;
    for (int i = 0; i < order.size(); ++i)
    {
        if (order.at(i) == name)
            break;
        if (order.at(i) != AppTracker::idleName())
            ++idx;
    }
    return paletteColor(idx % kPaletteSize);
}

QStringList buildAppOrder(const AppMap &apps)
{
    QVector<QPair<quint64, QString> > v;
    for (AppMap::const_iterator it = apps.constBegin(); it != apps.constEnd(); ++it)
    {
        if (it.value() == 0)
            continue;
        if (it.key() == AppTracker::idleName())
            continue;
        v.append(qMakePair(it.value(), it.key()));
    }
    std::sort(v.begin(), v.end(), qGreater<QPair<quint64, QString> >());

    QStringList order;
    for (int i = 0; i < v.size(); ++i)
        order << v.at(i).second;

    if (apps.value(AppTracker::idleName()) > 0)
        order << AppTracker::idleName();

    return order;
}

QString formatDuration(quint64 secs)
{
    if (secs >= 3600)
        return QString("%1 小时 %2 分").arg(secs / 3600).arg((secs % 3600) / 60);
    if (secs >= 60)
        return QString("%1 分 %2 秒").arg(secs / 60).arg(secs % 60);
    return QString("%1 秒").arg(secs);
}

// ==================== 24 小时时间线 ====================

TimeLineWidget::TimeLineWidget(QWidget *parent)
    : QWidget(parent)
    , m_empty(true)
{
}

void TimeLineWidget::setData(const QVector<AppMap> &hours, const QStringList &order)
{
    m_hours = hours;
    m_order = order;

    m_empty = true;
    for (int h = 0; h < m_hours.size(); ++h)
    {
        if (!m_hours.at(h).isEmpty())
        {
            m_empty = false;
            break;
        }
    }

    update();
}

void TimeLineWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);

    // 底色比外面浅一点点，让这块区域看起来像一块画布
    p.fillRect(rect(), QColor(0xFA, 0xF7, 0xF4));

    const int bottom = height() - 18;   // 底下留一行放小时刻度
    const int top    = 8;
    const int plotH  = bottom - top;
    if (plotH <= 10 || width() <= 0)
        return;

    if (m_empty)
    {
        QFont f = font();
        f.setPixelSize(14);
        p.setFont(f);
        p.setPen(QColor(0x8A, 0x7E, 0x74));
        p.drawText(QRectF(0, top, width(), plotH), Qt::AlignCenter, "这一天没有时长记录");
        return;
    }

    // 30 分钟那条虚线，给柱子当参照。没有参照物的话，
    // 光看柱子高矮判断不出"这是半小时还是一小时"。
    p.setPen(QPen(QColor(0xE6, 0xDE, 0xD6), 1, Qt::DashLine));
    p.drawLine(0, top + plotH / 2, width(), top + plotH / 2);

    const double colW = double(width()) / 24.0;

    QFont hourFont = font();
    hourFont.setPixelSize(12);
    p.setFont(hourFont);

    // 一小时 = 3600 秒 = 满格。用固定刻度而不是"按最大值缩放"，
    // 这样柱子的高度是有绝对含义的：满格就是一小时。
    const double pxPerSec = double(plotH) / 3600.0;
    const int    kShow    = 7;      // 一根柱子最多分 7 段，再碎就糊了

    for (int h = 0; h < 24; ++h)
    {
        const int x = int(h * colW);
        const int w = qMax(1, int(colW) - 2);

        if (h % 3 == 0 || h == 23)
        {
            p.setPen(QColor(0x8A, 0x7E, 0x74));
            p.drawText(QRectF(h * colW, bottom + 1, colW, 14),
                       Qt::AlignHCenter | Qt::AlignTop,
                       QString("%1").arg(h, 2, 10, QChar('0')));
        }

        if (h >= m_hours.size())
            continue;

        const AppMap &m = m_hours.at(h);
        if (m.isEmpty())
            continue;

        QVector<QPair<quint64, QString> > v;
        quint64 total = 0;
        for (AppMap::const_iterator it = m.constBegin(); it != m.constEnd(); ++it)
        {
            total += it.value();
            v.append(qMakePair(it.value(), it.key()));
        }
        if (total == 0)
            continue;
        std::sort(v.begin(), v.end(), qGreater<QPair<quint64, QString> >());

        p.setPen(Qt::NoPen);

        // 从底往上堆。前 7 名各自一个颜色，剩下的并成一段灰的。
        double     y     = bottom;
        const int  nShow = qMin(kShow, v.size());
        for (int i = 0; i < nShow; ++i)
        {
            const double segH = v.at(i).first * pxPerSec;
            p.fillRect(QRectF(x, y - segH, w, segH), colorOf(v.at(i).second, m_order));
            y -= segH;
        }
        if (v.size() > nShow)
        {
            quint64 rest = 0;
            for (int i = nShow; i < v.size(); ++i)
                rest += v.at(i).first;
            const double segH = rest * pxPerSec;
            p.fillRect(QRectF(x, y - segH, w, segH), QColor(0xC8, 0xC0, 0xB8));
        }
    }
}

// ==================== 程序时长排行条 ====================

// 一行的高度。字号提上来之后这里也得跟着长，不然两行会贴在一起。
// setData 和 paintEvent 都用它，改一处就行。
static const int kRowH = 34;

RankWidget::RankWidget(QWidget *parent)
    : QWidget(parent)
    , m_maxRows(10)
    , m_emptyText(QStringLiteral("今天还没有记录"))
{
    setFixedHeight(96);
}

void RankWidget::setMaxRows(int rows)
{
    m_maxRows = qMax(1, rows);
}

void RankWidget::setEmptyText(const QString &text)
{
    m_emptyText = text;
}

void RankWidget::setData(const AppMap &apps, const QStringList &order)
{
    m_apps  = apps;
    m_order = order;

    // 排行条按内容撑高度。让它跟着布局一起拉伸的话，条目少的时候
    // 底下会空一大片，把上面的时间线挤扁。
    const int n = qMin(m_maxRows, m_order.size());
    setFixedHeight(n > 0 ? (n * kRowH + 8) : 70);
    update();
}

void RankWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const int nameW = 170;   // 左边留给程序名
    const int timeW = 108;   // 右边留给时长

    if (m_order.isEmpty())
    {
        QFont ef = font();
        ef.setPixelSize(14);
        p.setFont(ef);
        p.setPen(QColor(0x8A, 0x7E, 0x74));
        p.drawText(rect(), Qt::AlignCenter, m_emptyText);
        return;
    }

    // 只画前几名。再多也看不过来，而且窗口就那么高。
    const int n = qMin(m_maxRows, m_order.size());

    quint64 maxSecs = 1;
    for (int i = 0; i < n; ++i)
        maxSecs = qMax(maxSecs, m_apps.value(m_order.at(i)));

    const double barH = 18.0;
    const double barW = qMax(20, width() - nameW - timeW);

    QFont nameFont = font();
    nameFont.setPixelSize(15);

    QFont timeFont = font();
    timeFont.setPixelSize(14);

    for (int i = 0; i < n; ++i)
    {
        const QString name = m_order.at(i);
        const quint64 secs = m_apps.value(name);
        const double  y    = i * kRowH + 4.0;

        p.setFont(nameFont);
        p.setPen(QColor(0x3A, 0x2A, 0x22));
        p.drawText(QRectF(0, y, nameW - 10, barH + 8),
                   Qt::AlignLeft | Qt::AlignVCenter, name);

        // 底槽。没有底槽的话，短条看起来就是"少了一截"，而不是"占了这么多"。
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xF0, 0xEB, 0xE6));
        p.drawRoundedRect(QRectF(nameW, y + 2, barW, barH), barH / 2, barH / 2);

        const double frac = double(secs) / double(maxSecs);
        p.setBrush(colorOf(name, m_order));
        p.drawRoundedRect(QRectF(nameW, y + 2, qMax(barH, barW * frac), barH),
                          barH / 2, barH / 2);

        p.setFont(timeFont);
        p.setPen(QColor(0x6B, 0x5A, 0x50));
        p.drawText(QRectF(width() - timeW, y, timeW - 4, barH + 8),
                   Qt::AlignRight | Qt::AlignVCenter, formatDuration(secs));
    }
}
