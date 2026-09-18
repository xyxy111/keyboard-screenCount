#ifndef THEME_H
#define THEME_H

#include <QColor>
#include <QString>

// 一整套界面配色。
//
// 界面上所有颜色都从这儿取，别在别处写死色号——不然加一套新风格的时候，
// 漏掉哪一处，那个控件就还留在旧配色上，看着像坏了。
// 想再加一套：照抄 theme.cpp 里任意一段函数、改改色号，再在 table() 末尾添一行就行。
struct Theme
{
    QString name;          // 右上角那排圆点的提示文字

    // ---- 底色，由浅到深 ----
    QColor window;         // 窗口底
    QColor surface;        // 药丸按钮、日期格的底
    QColor surfaceHover;   // 鼠标划过去
    QColor surfaceSoft;    // 再浅一档（还没到的日期、没数据的格子）
    QColor card;           // 缩小面板顶上那张高亮卡片的底（比 surface 更靠近主色）
    QColor canvas;         // 时间线那块画布
    QColor track;          // 排行条的底槽
    QColor line;           // 虚线、分隔

    // ---- 主色 ----
    QColor primary;        // 选中的药丸 / 选中的日期 / 热力图最高档
    QColor primaryHover;
    QColor primaryPressed;
    QColor accent;         // 次一级的强调：今天那圈描边、热力图倒数第二档
    QColor onPrimary;      // 压在 primary 上的字
    QColor onPrimarySoft;  // 同上，弱一档（选中日期底下那行小字）

    // ---- 文字 ----
    QColor textStrong;     // 正文、程序名
    QColor textNormal;     // 药丸上的字
    QColor textMuted;      // 小标题、说明
    QColor textFaint;      // 还没到的日期那种几乎看不见的字

    // ---- 热力图 ----
    QColor heat[5];        // 五档色阶：[0] 几乎不敲 … [4] 敲爆了
    QColor heatInkDark;    // 压在浅色档上的字
    QColor heatInkLight;   // 压在深色档上的字
    QColor heatLegend;     // 图例两头那两句说明

    // ---- 时间线 / 排行条 ----
    QColor idle;           // "空闲"固定一个中性灰，不参与下面的程序配色
    QColor appPalette[10]; // 程序按排行榜名次发色
};

// 当前正在用的那一套。画图的地方直接 theme().primary 这样取。
const Theme &theme();

// 指定第 i 套（跟当前用的是哪套无关）。右上角那排圆点要用它把每套的主色画出来。
const Theme &themeAt(int i);

int     themeCount();
QString themeName(int i);

// 换一套。换完界面不会自己变——得让 MainWindow 把样式重设一遍再重画
// （见 MainWindow::applyTheme）。
void setThemeIndex(int i);
int  themeIndex();

#endif // THEME_H
