#include "timepage.h"
#include "apptracker.h"
#include "apptimewidgets.h"
#include "theme.h"

#include <QFont>
#include <QLabel>
#include <QVBoxLayout>

// 小标题那行灰字。颜色跟着配色走，所以这儿是个函数、不是常量字符串。
static QString captionStyle()
{
    return QString("color: %1; font-size: 14px;").arg(theme().textMuted.name());
}

// 界面二：今天的前台程序时长。
//
// 上半部分是 24 小时时间线，下半部分是程序时长排行条。
// 这两块控件和历史页共用（见 apptimewidgets.h），这边只负责组装和写统计文案。
TimePage::TimePage(AppTracker *tracker, QWidget *parent)
    : QWidget(parent)
    , m_tracker(tracker)
    , m_line(nullptr)
    , m_rank(nullptr)
    , m_info(nullptr)
    , m_capLine(nullptr)
    , m_capRank(nullptr)
{
    m_info = new QLabel(this);
    m_info->setWordWrap(true);
    QFont infoFont = m_info->font();
    infoFont.setPixelSize(14);   // 默认那档（9pt ≈ 12px）在高分屏上看着太小
    m_info->setFont(infoFont);

    m_capLine = new QLabel("24 小时时间线（一根柱子一小时，满格 = 整整一小时）", this);
    m_capRank = new QLabel("今天的程序时长排行", this);
    applyTheme();

    m_line = new TimeLineWidget(this);
    m_line->setMinimumHeight(160);

    m_rank = new RankWidget(this);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(6);
    root->addWidget(m_info);
    root->addWidget(m_capLine);
    root->addWidget(m_line, 1);   // 剩下的高度全给时间线
    root->addWidget(m_capRank);
    root->addWidget(m_rank);      // 排行条自己撑高度，不参与拉伸
}

// 只改字色，不动字号——字号是 QFont 设的，往样式表里塞 font-size 会让
// "算宽度"和"画字"用两套字体（见 mainwindow.cpp 里标签栏那段注释）。
void TimePage::applyTheme()
{
    const QString info = QString("color: %1;").arg(theme().textStrong.name());
    m_info->setStyleSheet(info);
    m_capLine->setStyleSheet(captionStyle());
    m_capRank->setStyleSheet(captionStyle());
}

void TimePage::refresh()
{
    const AppMap apps = m_tracker->todayApps();

    // 排行只算一次，时间线和排行条共用——两边各排一次的话，
    // 万一顺序不一样，同一个程序在两个图里会是两个颜色。
    const QStringList order = buildAppOrder(apps);

    QVector<AppMap> hours;
    hours.reserve(24);
    for (int h = 0; h < 24; ++h)
        hours.append(m_tracker->todayHour(h));

    m_line->setData(hours, order);
    m_rank->setData(apps, order);

    // 内存里只有本周这一份数据，所以最后一项是"本周"而不是从头到尾的累计
    m_info->setText(QString("今天活跃 %1　·　空闲 %2　·　记录 %3 天　·　本周活跃 %4")
                    .arg(formatDuration(m_tracker->todayActive()))
                    .arg(formatDuration(m_tracker->todayIdle()))
                    .arg(m_tracker->days().size())
                    .arg(formatDuration(m_tracker->allActive())));
}
