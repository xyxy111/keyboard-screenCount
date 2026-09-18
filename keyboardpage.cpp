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
    , m_combos(nullptr)
    , m_baseAll(0)
{
    m_heat = new KeyHeatWidget(this);
    m_heat->setSource(m_hook);

    m_stats = new QLabel(this);
    m_stats->setWordWrap(true);
    QFont statsFont = m_stats->font();
    statsFont.setPixelSize(14);   // 默认那档（9pt ≈ 12px）在高分屏上看着太小
    m_stats->setFont(statsFont);

    // 第二行：今天按得最多的几个组合键。跟上面那行一样是纯文字，
    // 字号比上面小一档——它是"顺带看看"的信息，不该跟主统计抢注意力。
    m_combos = new QLabel(this);
    m_combos->setWordWrap(true);
    QFont comboFont = m_combos->font();
    comboFont.setPixelSize(13);
    m_combos->setFont(comboFont);

    applyTheme();

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(6);
    root->addWidget(m_heat, 1);
    root->addWidget(m_stats);
    root->addWidget(m_combos);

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
    m_combos->setStyleSheet(QString("color: %1;").arg(theme().textMuted.name()));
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

    // ---- 第二行：今天按得最多的几个组合键 ----
    // 组合键是"顺便记"的，一天下来可能一条都没有（比如只敲字不用快捷键），
    // 所以空的时候给一句人话，别留一行空白让人以为坏了。
    const QList<QPair<quint32, quint64> > combos = m_hook->todayTopCombos(5);
    if (combos.isEmpty())
    {
        m_combos->setText(QString("今日快捷键　还没有记录"));
    }
    else
    {
        QString line = "今日快捷键";
        for (int i = 0; i < combos.size(); ++i)
            line += QString("　%1 %2").arg(comboName(combos.at(i).first)).arg(combos.at(i).second);
        m_combos->setText(line);
    }
}
