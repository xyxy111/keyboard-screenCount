#include "appweeks.h"

#include <QDir>

QDate weekStart(const QDate &d)
{
    // dayOfWeek()：1=周一 ... 7=周日。减掉 (n-1) 天就落到周一。
    return d.addDays(-(d.dayOfWeek() - 1));
}

QDate weekEnd(const QDate &d)
{
    return weekStart(d).addDays(6);
}

QString weekTag(const QDate &d)
{
    // 两头都写全日期。跨月跨年的时候只写"09-14_09-20"会看不出年份，
    // 文件名还是啰嗦一点保险。
    return weekStart(d).toString("yyyy-MM-dd") + "_" + weekEnd(d).toString("yyyy-MM-dd");
}

QString historyDir(const QString &baseDir)
{
    const QString dir = baseDir + "/历史数据";

    // 第一次跑的时候这个目录还不存在，建出来。
    // QDir::mkpath 对已经存在的目录返回 true，所以不用先判断。
    QDir().mkpath(dir);
    return dir;
}
