#ifndef APPTIMEWIDGETS_H
#define APPTIMEWIDGETS_H

#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include "apptracker.h"   // 为了 AppMap

// 这一对控件原本长在 timepage.cpp 里。后来"历史记录"页也要按天看时间分布，
// 两边画的是同一种图，就挪出来共用了。放头文件里是因为两个 .cpp 都要用。

// 把一天的分布排成"从多到少"的名单，空闲排在最后——它不算"在用电脑"，
// 混在中间会把真正的排行搅乱。
//
// 时间线和排行条**必须**用同一份名单：颜色是按名次发的，
// 两边各排一次的话，同一个程序在两个图里会变成两个颜色。
QStringList buildAppOrder(const AppMap &apps);

// 秒数说成人话。整天显示"7325 秒"没人看得懂。
QString formatDuration(quint64 secs);

// 24 小时时间线：横着一共 24 根柱子，一根一小时，柱子里按程序分段堆叠。
class TimeLineWidget : public QWidget
{
public:
    explicit TimeLineWidget(QWidget *parent = nullptr);

    void setData(const QVector<AppMap> &hours, const QStringList &order);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<AppMap> m_hours;    // 24 项，每小时一张"程序 -> 秒数"
    QStringList     m_order;    // 当天的排行，用来决定颜色
    bool            m_empty;    // 一整天一条记录都没有，用来显示提示语
};

// 程序时长排行条：左边程序名、中间横条、右边时长。
class RankWidget : public QWidget
{
public:
    explicit RankWidget(QWidget *parent = nullptr);

    void setData(const AppMap &apps, const QStringList &order);

    // 最多画几行。历史页要同时塞下键盘热力图，只给 6 行。
    void setMaxRows(int rows);

    // 没有数据时中间那句提示。默认"今天还没有记录"。
    void setEmptyText(const QString &text);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    AppMap      m_apps;
    QStringList m_order;
    int         m_maxRows;
    QString     m_emptyText;
};

#endif // APPTIMEWIDGETS_H
