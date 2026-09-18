#ifndef HISTORYPAGE_H
#define HISTORYPAGE_H

#include <QDate>
#include <QVector>
#include <QWidget>

#include "apptracker.h"     // AppMap / DayHourMap
#include "keyboardhook.h"   // DayCounts / DayCountMap

class KeyHeatWidget;
class TimeLineWidget;
class RankWidget;
class QLabel;
class QPushButton;

// 顶上那条"周一到周日"的日期条：七个格子横着排，点哪个就切到哪天。
// 今天的格子会描一圈边（跟"选中"区分开：一个是今天，一个是你在看哪天），
// 已经过去的日子底下写着那天敲了多少次；还没到的日子是灰的，点了没用。
class WeekBar : public QWidget
{
    Q_OBJECT

public:
    explicit WeekBar(QWidget *parent = nullptr);

    void setWeek(const QDate &weekStart);          // 传这一周的周一
    void setSelected(const QDate &d);
    void setKeys(const QVector<quint64> &keys);    // 7 项，每天敲了多少次

signals:
    void dateClicked(const QDate &d);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    int cellAt(int x) const;      // 横坐标 -> 第几个格子，没落在格子上返回 -1

    QDate            m_weekStart;
    QDate            m_selected;
    QVector<quint64> m_keys;
};

// 界面三：历史记录。
//
// 数据是按周存的，所以这页也是按周翻：顶上一条横向的七天日期条，点哪天看哪天；
// 左右两个按钮翻上一周 / 下一周。当前这一周的数据在内存里，翻到旧周就去
// "历史数据"文件夹里把那一周的文件读回来。
//
// 下面是那一天的两块内容，上下排列：先键盘热力图，再使用时间（时间线 + 排行）。
class HistoryPage : public QWidget
{
    Q_OBJECT

public:
    explicit HistoryPage(KeyboardHook *hook, AppTracker *tracker, QWidget *parent = nullptr);

    // 定时器叫的。当前这一周的数据一直在涨，所以日期条和下面的图都要按需重算。
    void refresh();

    // 从别的页面跳过来看某一天（现在是年度页点格子用的）：
    // 把"看哪一周"和"看哪天"一起挪过去，再刷一遍。
    void showDate(const QDate &d);

    // 换配色之后由主窗口叫一下：把翻页按钮和几个小标题的样式重设一遍。
    void applyTheme();

private slots:
    void onDateClicked(const QDate &d);
    void onPrevWeek();
    void onNextWeek();

private:
    void gotoWeek(const QDate &weekStart);   // 换一周，星期几尽量不动
    void loadArchive();                      // 把旧周的数据从磁盘读回来
    void updateHeader();                     // 日期条 + 区间文字 + 两个翻页按钮的状态
    void paintDate(const QDate &d);

    // 取数据。看的是当前这一周就走内存，看旧周就走磁盘读回来的那份。
    DayCounts       countsOf(const QDate &d) const;
    QVector<AppMap> hoursOf(const QDate &d) const;
    AppMap          appsOf(const QDate &d) const;
    quint64         keysOf(const QDate &d) const;
    quint64         activeOf(const QDate &d) const;
    quint64         idleOf(const QDate &d) const;

    KeyboardHook   *m_hook;
    AppTracker     *m_tracker;

    QPushButton    *m_btnPrev;
    QPushButton    *m_btnNext;
    QLabel         *m_range;      // "2026-09-14 ~ 09-20 · 本周"
    WeekBar        *m_bar;

    QLabel         *m_capKeys;    // "键盘热力图 · 最常按 …"
    QLabel         *m_capTime;    // "使用时间 · 活跃 … · 空闲 …"
    KeyHeatWidget  *m_heat;
    TimeLineWidget *m_line;
    RankWidget     *m_rank;

    QDate m_week;        // 正在看的那一周的周一
    QDate m_selected;    // 正在看的那天
    QDate m_curWeek;     // 上次刷新时"当前这一周"是哪个周一，用来发现跨周

    bool        m_archive;      // true：看的是磁盘上的旧周
    QDate       m_archWeek;     // 读回来的那一周的周一
    DayCountMap m_archKeys;
    DayHourMap  m_archApps;

    // 缓存，用来判断"要不要重画"
    QDate   m_paintedDate;
    quint64 m_paintedKeys;
    quint64 m_paintedActive;
};

#endif // HISTORYPAGE_H
