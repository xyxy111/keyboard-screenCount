#ifndef KEYBOARDPAGE_H
#define KEYBOARDPAGE_H

#include <QWidget>
#include <QElapsedTimer>
#include <QString>

class KeyboardHook;
class KeyHeatWidget;
class QLabel;

// 界面一：键盘热力图。
// 上面是 104 键的自绘热力图，下面一行是今天 / 累计 / 本次运行的统计。
class KeyboardPage : public QWidget
{
    Q_OBJECT

public:
    explicit KeyboardPage(KeyboardHook *hook, QWidget *parent = nullptr);

    void refresh();          // 定时器叫的，重画热力图 + 更新统计

    // 下面那行统计的原文。主窗口"缩小"之后只剩这一行，得跟这儿保持一致，
    // 所以文案只在 refresh() 里拼一次，别的地方来拿现成的，不重复拼。
    QString statsText() const;

private:
    KeyboardHook  *m_hook;
    KeyHeatWidget *m_heat;
    QLabel        *m_stats;

    QElapsedTimer  m_clock;
    quint64        m_baseAll;   // 页面建好那一刻的累计数，用来算"本次运行"的增量
};

#endif // KEYBOARDPAGE_H
