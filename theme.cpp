#include "theme.h"

#include <QString>

// 五套配色。除了第一套"暖橙"是原本就有的，另外四套是按"同一套灰调底 + 换一个主色"
// 的路子配的：底色都压在接近白的一档，只有主色、热力色阶和程序配色换色相。
// 这样换风格的时候界面气质变了，但读数据的那部分（热力图、时间线）不会变得难认。
//
// 五套的色相分别是：暖橙（砖红）· 松绿 · 雾蓝 · 藕紫 · 玫瑰。
// 底色和灰阶参考了 Catppuccin Latte、Solarized、Nord 这几套公开配色方案的思路，
// 主色和色阶是为了这个工具自己配的——那几个方案的强调色对这个界面来说太艳了。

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

// ---------------- 2. 松绿 ----------------
Theme themeGreen()
{
    Theme t;
    t.name = "松绿";

    t.window         = c("#FCFDFC");
    t.surface        = c("#E9F0EB");
    t.surfaceHover   = c("#DCE8E0");
    t.surfaceSoft    = c("#F4F8F5");
    t.card           = c("#E6F1EB");
    t.canvas         = c("#F7FAF8");
    t.track          = c("#E4EDE7");
    t.line           = c("#D8E5DC");

    t.primary        = c("#2F6B4F");
    t.primaryHover   = c("#275A42");
    t.primaryPressed = c("#1F4A36");
    t.accent         = c("#6FA287");
    t.onPrimary      = c("#FFFFFF");
    t.onPrimarySoft  = c("#D2E4DA");

    t.textStrong     = c("#24312A");
    t.textNormal     = c("#55685D");
    t.textMuted      = c("#7E9186");
    t.textFaint      = c("#B9C7BE");

    setHeat(t, "#F3F7F5", "#CEDFD6", "#A5C5B4", "#6FA287", "#2F6B4F");
    t.heatInkDark    = c("#26402F");
    t.heatInkLight   = c("#FFFFFF");
    t.heatLegend     = c("#4A6B57");

    t.idle           = c("#D5DDD9");
    static const char *app[10] = {
        "#2F6B4F", "#4E8A6B", "#7FA85D", "#A8B060", "#6AA495",
        "#4F8C9C", "#6E86AE", "#9A8FB0", "#A3A79B", "#6E7A70"
    };
    setAppColors(t, app);
    return t;
}

// ---------------- 3. 雾蓝 ----------------
Theme themeBlue()
{
    Theme t;
    t.name = "雾蓝";

    t.window         = c("#FCFDFE");
    t.surface        = c("#E8EDF3");
    t.surfaceHover   = c("#DBE3EC");
    t.surfaceSoft    = c("#F4F7FA");
    t.card           = c("#E7EEF6");
    t.canvas         = c("#F7FAFC");
    t.track          = c("#E3EAF1");
    t.line           = c("#D6E0EA");

    t.primary        = c("#3F5F8A");
    t.primaryHover   = c("#365174");
    t.primaryPressed = c("#2C4260");
    t.accent         = c("#7C9CC0");
    t.onPrimary      = c("#FFFFFF");
    t.onPrimarySoft  = c("#D5E2F0");

    t.textStrong     = c("#25303C");
    t.textNormal     = c("#556472");
    t.textMuted      = c("#7C8B99");
    t.textFaint      = c("#B6C2CD");

    setHeat(t, "#F1F5F8", "#C9D5E4", "#9CB4CE", "#7C9CC0", "#3F5F8A");
    t.heatInkDark    = c("#2A3B4F");
    t.heatInkLight   = c("#FFFFFF");
    t.heatLegend     = c("#4A6480");

    t.idle           = c("#D5D8DD");
    static const char *app[10] = {
        "#3F5F8A", "#5A7FA8", "#82A3C4", "#6E9E9A", "#7FA87A",
        "#B0A06A", "#B08A96", "#9A8FB0", "#A8ADB5", "#6A7280"
    };
    setAppColors(t, app);
    return t;
}

// ---------------- 4. 藕紫 ----------------
Theme themePurple()
{
    Theme t;
    t.name = "藕紫";

    t.window         = c("#FDFCFE");
    t.surface        = c("#EAE8F0");
    t.surfaceHover   = c("#DEDCE8");
    t.surfaceSoft    = c("#F5F4F9");
    t.card           = c("#EDE7F6");
    t.canvas         = c("#F8F7FB");
    t.track          = c("#E6E4EE");
    t.line           = c("#DCDAE8");

    t.primary        = c("#6B4E90");
    t.primaryHover   = c("#5D437E");
    t.primaryPressed = c("#4F386B");
    t.accent         = c("#9A7BB8");
    t.onPrimary      = c("#FFFFFF");
    t.onPrimarySoft  = c("#E1D2F4");

    t.textStrong     = c("#3F3D57");
    t.textNormal     = c("#5C5F77");
    t.textMuted      = c("#7C7F95");
    t.textFaint      = c("#BCC0CC");

    setHeat(t, "#F5F2F8", "#D6CBE2", "#B59FCB", "#9A7BB8", "#6B4E90");
    t.heatInkDark    = c("#412267");
    t.heatInkLight   = c("#FFFFFF");
    t.heatLegend     = c("#67488E");

    t.idle           = c("#D8D5DD");
    static const char *app[10] = {
        "#6B4E90", "#8A6BAE", "#A98BC4", "#9A8FB0", "#7E8AA8",
        "#6E9E9A", "#7FA87A", "#B0A06A", "#ABA3B0", "#6E6478"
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
const Theme *table()
{
    static const Theme t[5] = {
        themeWarm(), themeGreen(), themeBlue(), themePurple(), themeRose()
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
