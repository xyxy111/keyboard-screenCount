#ifndef KEYHEATWIDGET_H
#define KEYHEATWIDGET_H

#include <QWidget>
#include <QVector>

class KeyboardHook;

// 次数 -> 颜色（t 是 0~1 的归一化热度）。日历弹窗也要用，所以提到头文件里来。
QColor heatColor(double t);

// 次数 -> 0~1 的热度。用对数归一化：按键次数的分布极不均匀
// （空格、E 之类的比 F12 高出几百倍），直接按最大值线性映射的话，
// 除了最热的那几个键其他全是冷的，看不出层次。
double heatNorm(quint64 c, quint64 maxC);

// 把每个键的按键次数画成一张键盘热力图。
// 颜色越"热"说明这个键按得越多。
class KeyHeatWidget : public QWidget
{
    Q_OBJECT

public:
    explicit KeyHeatWidget(QWidget *parent = nullptr);

    void setSource(KeyboardHook *hook);              // 跟着钩子的"今天"走，实时刷新
    void setCounts(const QVector<quint64> &counts);  // 用一份固定数据（看历史里的某一天）
    void refresh();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    quint64 countOf(int vk) const;
    quint64 maxOf() const;

    KeyboardHook     *m_hook;
    QVector<quint64>  m_counts;   // m_hook 为空的时候用这份数据
};

#endif // KEYHEATWIDGET_H
