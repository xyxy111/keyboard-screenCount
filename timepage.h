#ifndef TIMEPAGE_H
#define TIMEPAGE_H

#include <QWidget>

class AppTracker;
class TimeLineWidget;
class RankWidget;
class QLabel;

// 界面二：前台程序时长。
//
// 上半部分是一张 24 小时时间线：横着一共 24 根柱子，一根柱子就是一个小时，
// 柱子里按程序分段堆叠——所以柱子的高度直接就是"这一小时里电脑被用了多久"，
// 一眼能看出自己是几点开始干活、几点摸的鱼。
//
// 下半部分是今天的程序时长排行条，谁占的时间多一目了然。
class TimePage : public QWidget
{
    Q_OBJECT

public:
    explicit TimePage(AppTracker *tracker, QWidget *parent = nullptr);

    // 定时器叫的。数据每秒都在涨，所以这里不做缓存，直接重算重画。
    void refresh();

private:
    AppTracker     *m_tracker;
    TimeLineWidget *m_line;
    RankWidget     *m_rank;
    QLabel         *m_info;
};

#endif // TIMEPAGE_H
