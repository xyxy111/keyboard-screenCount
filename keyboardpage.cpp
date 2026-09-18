#include "keyboardpage.h"
#include "keyboardhook.h"
#include "keyheatwidget.h"
#include "theme.h"

#include <QLabel>
#include <QVBoxLayout>

KeyboardPage::KeyboardPage(KeyboardHook *hook, QWidget *parent)
    : QWidget(parent)
    , m_hook(hook)
    , m_heat(nullptr)
    , m_stats(nullptr)
    , m_baseAll(0)
{
    m_heat = new KeyHeatWidget(this);
    m_heat->setSource(m_hook);

    m_stats = new QLabel(this);
    m_stats->setWordWrap(true);
    QFont statsFont = m_stats->font();
    statsFont.setPixelSize(14);   // 默认那档（9pt ≈ 12px）在高分屏上看着太小
    m_stats->setFont(statsFont);
    applyTheme();

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);
    root->addWidget(m_heat, 1);
    root->addWidget(m_stats);

    m_baseAll = m_hook->allTotal();
    m_clock.start();

    refresh();
}

QString KeyboardPage::statsText() const
{
    return m_stats->text();
}

// 只改字色，不动字号——字号是用 QFont 设的，这里往样式表里塞 font-size
// 反而会让"算宽度"和"画字"用两套字体（见 mainwindow.cpp 里标签栏那段注释）。
void KeyboardPage::applyTheme()
{
    m_stats->setStyleSheet(QString("color: %1;").arg(theme().textStrong.name()));
}

void KeyboardPage::refresh()
{
    m_heat->refresh();

    m_num.today    = m_hook->todayTotal();
    m_num.week     = m_hook->allTotal();
    m_num.weekDays = m_hook->days().size();
    m_num.session  = (m_num.week >= m_baseAll) ? (m_num.week - m_baseAll) : m_num.week;

    const qint64 secs = m_clock.elapsed() / 1000;
    m_num.sessionDur = QString("%1:%2")
                       .arg(secs / 60, 2, 10, QChar('0'))
                       .arg(secs % 60, 2, 10, QChar('0'));

    const double minutes = secs / 60.0;
    m_num.perMinute = (minutes > 0.05) ? int(double(m_num.session) / minutes + 0.5) : 0;

    // 找出今天按得最多的那个键
    int     hotVk    = -1;
    quint64 hotCount = 0;
    for (int vk = 0; vk < 256; ++vk)
    {
        const quint64 c = m_hook->todayCount(vk);
        if (c > hotCount)
        {
            hotCount = c;
            hotVk    = vk;
        }
    }

    m_num.hotKey   = (hotVk < 0) ? QString("—") : idxName(hotVk);
    m_num.hotCount = hotCount;

    // 数据是按周存的，内存里只有本周这一份，所以这里就是"本周"。
    // 写"累计"会让人以为是从头到尾的总数，不准。
    m_stats->setText(QString("今天 %1 次　·　本周 %2 次 / %3 天　·　本次 %4 次（%5，%6 次/分钟）　·　今天最热 %7")
                     .arg(m_num.today)
                     .arg(m_num.week)
                     .arg(m_num.weekDays)
                     .arg(m_num.session)
                     .arg(m_num.sessionDur)
                     .arg(m_num.perMinute)
                     .arg(hotCount > 0 ? QString("%1 (%2)").arg(m_num.hotKey).arg(m_num.hotCount)
                                       : QString("—")));
}
