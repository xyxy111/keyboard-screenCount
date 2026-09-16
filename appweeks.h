#ifndef APPWEEKS_H
#define APPWEEKS_H

#include <QDate>
#include <QString>

// 这个程序是"按周"管数据的：一周就是周一到周日，七天一个阶段。
// 数据只留当前这一周，往前的周各自存成文件。这几个函数好几处都要用
// （两个数据类、历史页的周条、主窗口的跨周处理），所以单独拎出来。

// 包含 d 的那一周的周一。
// Qt 里 dayOfWeek() 是 1=周一 ... 7=周日，所以周一减 0 天、周日减 6 天。
QDate weekStart(const QDate &d);

// 那一周的周日
QDate weekEnd(const QDate &d);

// 周区间标签，用来拼文件名："2026-09-14_2026-09-20"
QString weekTag(const QDate &d);

// 数据总目录：exe 旁边的"历史数据"文件夹，不存在就建出来。
// baseDir 传 QCoreApplication::applicationDirPath() 的结果。
QString historyDir(const QString &baseDir);

#endif // APPWEEKS_H
