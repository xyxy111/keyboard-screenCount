#include "theme.h"

#include <QString>

// 五套配色。除了"暖橙"是原本就有的，另外四套是按"同一套灰调底 + 换一个主色"
// 的路子配的：底色都压在接近白的一档，只有主色、热力色阶和程序配色换色相。
// 这样换风格的时候界面气质变了，但读数据的那部分（热力图、时间线）不会变得难认。
//
// 五套的色相分别是：暖橙（砖红）· 酒红 · 橄榄 · 天蓝 · 玫瑰。
// 底色和灰阶参考了 Catppuccin Latte、Solarized、Nord 这几套公开配色方案的思路，
// 主色和色阶是为了这个工具自己配的——那几个方案的强调色对这个界面来说太艳了。
//
// ★ 配热力色阶的铁律：**中间三档必须有饱和度，不能往灰里走**。
//   早先那版松绿/雾蓝/藕紫被用户全盘否掉，主色没毛病，就是中间档配成了
//   #A5C5B4 / #9CB4CE / #B59FCB 这种灰扑扑的色，铺满一屏像一块脏颜色。
//   对照暖橙的 #EFA07A、玫瑰的 #D7827E——中间档本身就艳，所以好看。
//
// 除了"暖橙"和"玫瑰"是手调的，酒红/橄榄/天蓝这三套的派生色（底色、灰阶、
// 按钮 hover/pressed、程序配色）是用 _build_verify/_gen_theme.py 按 HSL 算出来的，
// 规则是从暖橙和玫瑰上反推的。要改配色建议还是走那个脚本，别手调。

namespace {

QColor c(const char *hex)
{
    return QColor(QString::fromLatin1(hex));
}

// 五档热力色阶。写成一排参数是为了在表里一眼看出"从浅到深"这个顺序。
void setHeat(Theme &t, const char *h0, const char *h1,
             const char *h2, const char *h3, const char *h4)
{
    const char *p[5] = { h0, h1, h2, h3, h4 };
    for (int i = 0; i < 5; ++i)
        t.heat[i] = c(p[i]);
}

// 程序配色。第一格固定跟主色一样，这样排行榜第一名那个条跟整体是一个色。
void setAppColors(Theme &t, const char *const *p)
{
    for (int i = 0; i < 10; ++i)
        t.appPalette[i] = c(p[i]);
}

// ---------------- 1. 暖橙（默认，就是原来那套） ----------------
Theme themeWarm()
{
    Theme t;
    t.name = "暖橙";

    t.window         = c("#FFFFFF");
    t.surface        = c("#F2ECE7");
    t.surfaceHover   = c("#E8DED6");
    t.surfaceSoft    = c("#F8F5F2");
    t.card           = c("#F9EDE5");
    t.canvas         = c("#FAF7F4");
    t.track          = c("#F0EBE6");
    t.line           = c("#E6DED6");

    t.primary        = c("#A8401A");
    t.primaryHover   = c("#8F3515");
    t.primaryPressed = c("#77290F");
    t.accent         = c("#E2704A");
    t.onPrimary      = c("#FFFFFF");
    t.onPrimarySoft  = c("#F7DDD1");

    t.textStrong     = c("#3A2A22");
    t.textNormal     = c("#6B5A50");
    t.textMuted      = c("#8A7E74");
    t.textFaint      = c("#C4BAB2");

    setHeat(t, "#FDF1EB", "#F5C8B1", "#EFA07A", "#E2704A", "#A8401A");
    t.heatInkDark    = c("#6B3A26");
    t.heatInkLight   = c("#FFFFFF");
    t.heatLegend     = c("#8A5A48");

    t.idle           = c("#DCD6D0");
    static const char *app[10] = {
        "#A8401A", "#E2704A", "#D9A441", "#8A9A5B", "#6F9E8E",
        "#5B8CA8", "#8A7CA8", "#C97B8E", "#B0A18C", "#7A6E5D"
    };
    setAppColors(t, app);
    return t;
}

// ---------------- 2. 酒红 ----------------
Theme themeWine()
{
    Theme t;
    t.name = "酒红";

    t.window         = c("#FFFCFC");
    t.surface        = c("#F2E7E9");
    t.surfaceHover   = c("#E8D6D9");
    t.surfaceSoft    = c("#F8F2F3");
    t.card           = c("#F9E5E7");
    t.canvas         = c("#FAF4F5");
    t.track          = c("#F0E6E8");
    t.line           = c("#E6D6D9");

    t.primary        = c("#7E2338");
    t.primaryHover   = c("#6C1B2E");
    t.primaryPressed = c("#591524");
    t.accent         = c("#BE5A70");
    t.onPrimary      = c("#FFFFFF");
    t.onPrimarySoft  = c("#F3CED7");

    t.textStrong     = c("#533C40");
    t.textNormal     = c("#785E63");
    t.textMuted      = c("#978285");
    t.textFaint      = c("#CBC2C4");

    setHeat(t, "#FCF0F2", "#F0C6CD", "#DE93A2", "#BE5A70", "#7E2338");
    t.heatInkDark    = c("#5C1A2A");
    t.heatInkLight   = c("#FFFFFF");
    t.heatLegend     = c("#8A4A58");

    t.idle           = c("#D9D3D4");
    static const char *app[10] = {
        "#7E2338", "#BE5A70", "#C97A4E", "#C9A94E", "#8A9A5B",
        "#5F9E8E", "#5B8CA8", "#8A7CA8", "#B07A9E", "#8A7565"
    };
    setAppColors(t, app);
    return t;
}

// ---------------- 3. 橄榄 ----------------
Theme themeOlive()
{
    Theme t;
    t.name = "橄榄";

    t.window         = c("#FDFEF8");
    t.surface        = c("#F2F2E7");
    t.surfaceHover   = c("#E8E8D6");
    t.surfaceSoft    = c("#F8F8F2");
    t.card           = c("#F4F9E5");
    t.canvas         = c("#FAFAF4");
    t.track          = c("#F0F0E6");
    t.line           = c("#E6E6D6");

    t.primary        = c("#5A6414");
    t.primaryHover   = c("#48500E");
    t.primaryPressed = c("#353C09");
    t.accent         = c("#8E9A32");
    t.onPrimary      = c("#FFFFFF");
    t.onPrimarySoft  = c("#EEF3CE");

    t.textStrong     = c("#53533C");
    t.textNormal     = c("#78785E");
    t.textMuted      = c("#979782");
    t.textFaint      = c("#CBCBC2");

    setHeat(t, "#F8F9E8", "#DFE4B0", "#C0C973", "#8E9A32", "#5A6414");
    t.heatInkDark    = c("#3E460C");
    t.heatInkLight   = c("#FFFFFF");
    t.heatLegend     = c("#6A7228");

    t.idle           = c("#D9D9D3");
    static const char *app[10] = {
        "#5A6414", "#8E9A32", "#C9A83E", "#C97A3E", "#B05A4E",
        "#5F9E8E", "#5B8CA8", "#8A7CA8", "#B07A9E", "#8A7A62"
    };
    setAppColors(t, app);
    return t;
}

// ---------------- 4. 天蓝 ----------------
Theme themeSky()
{
    Theme t;
    t.name = "天蓝";

    t.window         = c("#FCFDFF");
    t.surface        = c("#E7EBF2");
    t.surfaceHover   = c("#D6DEE8");
    t.surfaceSoft    = c("#F2F5F8");
    t.card           = c("#E5EDF9");
    t.canvas         = c("#F4F7FA");
    t.track          = c("#E6EAF0");
    t.line           = c("#D6DDE6");

    t.primary        = c("#14548C");
    t.primaryHover   = c("#0F4778");
    t.primaryPressed = c("#0A3963");
    t.accent         = c("#2E88D0");
    t.onPrimary      = c("#FFFFFF");
    t.onPrimarySoft  = c("#CEE2F3");

    t.textStrong     = c("#3C4553");
    t.textNormal     = c("#5E6978");
    t.textMuted      = c("#828B97");
    t.textFaint      = c("#C2C6CB");

    setHeat(t, "#EAF4FD", "#B4D9F5", "#74B4EA", "#2E88D0", "#14548C");
    t.heatInkDark    = c("#0E3C66");
    t.heatInkLight   = c("#FFFFFF");
    t.heatLegend     = c("#2F6A9C");

    t.idle           = c("#D3D6D9");
    static const char *app[10] = {
        "#14548C", "#2E88D0", "#3E9AA8", "#4E9E76", "#8AA85B",
        "#C9A83E", "#C97A4E", "#B4637A", "#8A7CA8", "#7A8A9E"
    };
    setAppColors(t, app);
    return t;
}

// ---------------- 5. 玫瑰 ----------------
Theme themeRose()
{
    Theme t;
    t.name = "玫瑰";

    t.window         = c("#FFFDFC");
    t.surface        = c("#F2EAE1");
    t.surfaceHover   = c("#EBE0D6");
    t.surfaceSoft    = c("#F8F3EE");
    t.card           = c("#F8E9EC");
    t.canvas         = c("#FAF6F2");
    t.track          = c("#EFE6DD");
    t.line           = c("#EADFD4");

    t.primary        = c("#B4637A");
    t.primaryHover   = c("#9E5468");
    t.primaryPressed = c("#874556");
    t.accent         = c("#D7827E");
    t.onPrimary      = c("#FFFFFF");
    t.onPrimarySoft  = c("#F4D2DB");

    t.textStrong     = c("#575279");
    t.textNormal     = c("#797593");
    t.textMuted      = c("#9893A5");
    t.textFaint      = c("#C9C3D0");

    setHeat(t, "#FAF0EF", "#EBC4C2", "#DB928F", "#D7827E", "#B4637A");
    t.heatInkDark    = c("#672236");
    t.heatInkLight   = c("#FFFFFF");
    t.heatLegend     = c("#8E485C");

    t.idle           = c("#DDD5D7");
    static const char *app[10] = {
        "#B4637A", "#D7827E", "#E0A08C", "#C9A06A", "#A8A87A",
        "#7FA89A", "#8A9AB0", "#B08AA8", "#B5A8A5", "#7E6E70"
    };
    setAppColors(t, app);
    return t;
}

// 五套排在一起。加新风格就往这个数组末尾加一个，别插在中间——
// 存到配置里的是下标，插在中间会把用户上次选的风格串掉。
// （这次是把中间三套整个换掉、下标原地不动，所以配置不用动。）
const Theme *table()
{
    static const Theme t[5] = {
        themeWarm(), themeWine(), themeOlive(), themeSky(), themeRose()
    };
    return t;
}

const int kThemeCount = 5;

int g_index = 0;   // 当前用的是第几套

}  // namespace

const Theme &theme()
{
    return table()[g_index];
}

const Theme &themeAt(int i)
{
    if (i < 0 || i >= kThemeCount)
        i = 0;
    return table()[i];
}

int themeCount()
{
    return kThemeCount;
}

QString themeName(int i)
{
    if (i < 0 || i >= kThemeCount)
        i = 0;
    return table()[i].name;
}

void setThemeIndex(int i)
{
    if (i < 0 || i >= kThemeCount)
        i = 0;
    g_index = i;
}

int themeIndex()
{
    return g_index;
}
