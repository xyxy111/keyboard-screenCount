#include "keyboardpage.h"
#include "keyboardhook.h"
#include "keyheatwidget.h"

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

void KeyboardPage::refresh()
{
    m_heat->refresh();

    const quint64 today    = m_hook->todayTotal();
    const quint64 all      = m_hook->allTotal();
    const quint64 session  = (all >= m_baseAll) ? (all - m_baseAll) : all;
    const int     dayCount = m_hook->days().size();

    const qint64  secs = m_clock.elapsed() / 1000;
    const QString dur  = QString("%1:%2")
                         .arg(secs / 60, 2, 10, QChar('0'))
                         .arg(secs % 60, 2, 10, QChar('0'));

    const double minutes = secs / 60.0;
    const double kpm     = (minutes > 0.05) ? (double(session) / minutes) : 0.0;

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

    const QString hot = (hotVk < 0)
                        ? QString("—")
                        : QString("%1 (%2)").arg(idxName(hotVk)).arg(hotCount);

    // 数据是按周存的，内存里只有本周这一份，所以这里就是"本周"。
    // 写"累计"会让人以为是从头到尾的总数，不准。
    m_stats->setText(QString("今天 %1 次　·　本周 %2 次 / %3 天　·　本次 %4 次（%5，%6 次/分钟）　·　今天最热 %7")
                     .arg(today)
                     .arg(all)
                     .arg(dayCount)
                     .arg(session)
                     .arg(dur)
                     .arg(kpm, 0, 'f', 0)
                     .arg(hot));
}
