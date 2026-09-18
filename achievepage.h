#ifndef ACHIEVEPAGE_H
#define ACHIEVEPAGE_H

#include <QDate>
#include <QMap>
#include <QString>
#include <QVector>
#include <QWidget>

#include "keyboardhook.h"   // DayCountMap / kKeyCount

class QLabel;
class QFrame;

// 一条成就。value / target 决定进度条走到哪儿，got 决定它是亮的还是灰的。
//
// got 不单独存，由 value >= target 算出来，省得两边对不上。
struct Achievement
{
    QString name;          // "万次敲击"
    QString desc;          // "累计敲下 10,000 次"
    quint64 value  = 0;    // 现在到多少了
    quint64 target = 1;    // 目标
    bool    got    = false;
};

// 二十四条成就，排成两列。
//
// 整块自绘，而不是摆二十四个 QWidget 加一堆布局：一来行高要按窗口高度摊
// （窗口拉小了得自动压扁，不能冒出一根滚动条），二来每行里是"圆徽章 + 两行字 +
// 一条进度条"，用布局拼出来反而更难对齐。这跟热力图、日期条是同一个路子。
class AchListWidget : public QWidget
{
    Q_OBJECT

public:
    explicit AchListWidget(QWidget *parent = nullptr);

    void setItems(const QVector<Achievement> &items);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<Achievement> m_items;
};

// 界面四：成就。
//
// 顶上一条总览（已解锁几个 + 累计数字），下面二十四条成就排成两列。
//
// 这一页的数字跟别的页不一样：别的页看的是"本周"或"某一天"，这里要的是**全时段**。
// 而 KeyboardHook 内存里只装当前这一周，所以切到这一页的时候得去"历史数据"
// 目录把以前每周的文件都读回来（见 reload()）。
//
// 那批文件是死的，扫一次就够了，所以拖到真正切过来的时候才扫——不放在启动路径上，
// 免得程序一打开先卡一下。
class AchievePage : public QWidget
{
    Q_OBJECT

public:
    explicit AchievePage(KeyboardHook *hook, const QString &dataDir, QWidget *parent = nullptr);

    // 定时器叫的。只把"本周这七天"重新合进来，不重扫磁盘。
    void refresh();

    // 切到这一页的时候叫。扫过一次就不扫了（除非中间换了周）。
    void reload();

    // 换配色之后由主窗口叫一下：重设那几行字的样式，再让列表重画。
    void applyTheme();

private:
    void scanOldWeeks();   // 磁盘上的旧周 -> m_oldPerDay / m_oldKeySum
    void compute();        // 旧周 + 本周 -> 二十四条成就

    KeyboardHook *m_hook;
    QString       m_dir;

    QFrame  *m_hero;
    QLabel  *m_heroKey;    // "已解锁"
    QLabel  *m_heroVal;    // "7 / 24"
    QLabel  *m_heroInfo;   // "累计 … 次　·　有记录 … 天　·　最长连续 … 天"

    AchListWidget *m_list;

    // ---- 磁盘上那批旧周的汇总（扫一次，之后一直用）----
    // 只留"日期 -> 当天敲了多少次"和"每个键一共敲了多少次"这两份，
    // 不带每天的 256 项明细——那份没人用，白占内存。
    QMap<QDate, quint64> m_oldPerDay;
    QVector<quint64>     m_oldKeySum;   // kKeyCount 项

    bool  m_scanned;
    QDate m_scannedWeek;   // 扫的时候"当前这一周"是哪一周，用来发现换周
};

#endif // ACHIEVEPAGE_H
