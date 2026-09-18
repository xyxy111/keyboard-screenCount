#ifndef YEARPAGE_H
#define YEARPAGE_H

#include <QDate>
#include <QMap>
#include <QPair>
#include <QString>
#include <QVector>
#include <QWidget>

class KeyboardHook;
class QLabel;

// 一年一张的"贡献图"：横着 53 列（一周一列），竖着 7 行（周一到周日），
// 每个小方格是一天，颜色越深那天敲得越多。GitHub 个人主页上那张图就是这个样子。
//
// 为什么值得单独做一页：现在那三个页面看的都是"某一天"或"某一周"，
// 看不出长周期的趋势——这个月是不是比上个月勤快、有没有连着几天没碰电脑，
// 得把一年摊平了才看得出来。
class YearHeatWidget : public QWidget
{
    Q_OBJECT

public:
    explicit YearHeatWidget(QWidget *parent = nullptr);

    void setYear(int year);
    void setCounts(const QMap<QDate, quint64> &counts);

    // ★ 这个控件的高度是"按宽度算出来"的，见 naturalHeight()。
    //   不这么做的话，页面剩下来的竖向空间会全塞给它：格子因为宽度的限制
    //   只能那么大，于是图挤在最上面、底下那条图例孤零零挂在半空、
    //   再往下是一大片空白。
    int naturalHeight(int w) const;

signals:
    void dayClicked(const QDate &d);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QDate gridStart() const;              // 这一格网格的左上角是哪天（1月1日所在那周的周一）
    int   columnCount() const;            // 一共多少列
    QDate dateAt(int col, int row) const;
    QDate dateAtPos(const QPoint &p) const;   // 鼠标落在哪一天上，没落在格子上返回无效日期

    int m_year;
    QMap<QDate, quint64> m_counts;
    QDate m_hover;

    // 分档阈值。用四分位数而不是"除以最大值"，因为绝大多数人的日产量都挤在
    // 中间一小段，按最大值线性分档的话所有格子会是一个颜色，图就白画了。
    quint64 m_q1, m_q2, m_q3;
    quint64 m_max;
};

// 一排"成就"小徽章。达成的填主色，没达成的是一块浅灰。
class BadgeRow : public QWidget
{
    Q_OBJECT

public:
    explicit BadgeRow(QWidget *parent = nullptr);

    // 第二个参数是"拿到了没有"
    void setBadges(const QVector<QPair<QString, bool> > &badges);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<QPair<QString, bool> > m_badges;
};

// 十二根柱子，一个月一根，高度按那个月敲了多少次来。
//
// 贡献图看的是"哪一天"，这个看的是"哪个月"——两个尺度合起来才看得出趋势。
// 顺带也把年度页下半部分那片空白填上了。
class MonthBars : public QWidget
{
    Q_OBJECT

public:
    explicit MonthBars(QWidget *parent = nullptr);

    void setData(const QVector<quint64> &months, int highlightMonth);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<quint64> m_months;   // 12 项，没有的月份是 0
    int m_highlight;             // 今年的话把当月那根描出来，跨年看旧年就没有
};

// 界面四：年度。
//
// 上面是那一年的贡献图，下面两行：一行年度数字，一行成就徽章。
// 点图上任意一天会跳到历史页那天，看当天的详细数据。
//
// 数据来源：今年每一周的 keyheat 文件（在"历史数据"文件夹里）。
// 当前这一周不在磁盘上，走内存里那份，这样今天的数据是实时的。
class YearPage : public QWidget
{
    Q_OBJECT

public:
    explicit YearPage(KeyboardHook *hook, QWidget *parent = nullptr);

    // 从磁盘把整年重新读一遍。**开销不小（五十几个文件）**，所以只在切到这一页
    // 的时候叫一次，别放进每秒的定时器里。
    void reload();

    // 定时器叫的。只把"当前这一周"那几天从内存里更新一下，再重算下面那些数字。
    void refresh();

    void applyTheme();

signals:
    void dayActivated(const QDate &d);   // 点了某一天，主窗口据此跳到历史页

private slots:
    void onDayClicked(const QDate &d);

private:
    void updateStats();

    KeyboardHook   *m_hook;
    YearHeatWidget *m_heat;
    MonthBars      *m_months;
    QLabel         *m_stats;
    QLabel         *m_capMonths;   // "每月总量"
    QLabel         *m_caption;     // "今年成就"
    BadgeRow       *m_badges;

    int     m_year;          // 图上画的是哪一年
    bool    m_loaded;        // 整年数据读过了没有
    QMap<QDate, quint64> m_counts;   // 这一年每天敲了多少次（只装今年）

    quint64 m_total;
    quint64 m_max;
    QDate   m_maxDay;
    int     m_activeDays;
    int     m_streak;        // 到今天为止的连续记录天数
    int     m_bestStreak;    // 今年最长的一段
};

#endif // YEARPAGE_H
