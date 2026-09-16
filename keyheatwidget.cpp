#include "keyheatwidget.h"
#include "keyboardhook.h"

#include <QPainter>
#include <QFontMetrics>
#include <QPaintEvent>
#include <cmath>

namespace {

// 键盘上的一个键：在布局里的位置和宽度。
// x / y / w 的单位都是"一个标准字母键的宽度"，x 从左往右，y 从上往下。
struct KeyCell
{
    int         vk;
    double      x;
    double      y;
    double      w;
    const char *label;
};

// 整张布局图的尺寸（单位同上）
const double kTotalUnits = 18.5;
const double kTotalRows  = 6.0;

// 104 键布局坐标表。想加数字小键盘的话，照着格式在末尾补几行就行，
// 记得把 kTotalUnits 也一起改大。
const KeyCell kKeys[] =
{
    // ---------------- 功能键行 ----------------
    { VK_ESCAPE,    0.00, 0, 1.00, "Esc" },
    { VK_F1,        2.00, 0, 1.00, "F1"  },
    { VK_F2,        3.00, 0, 1.00, "F2"  },
    { VK_F3,        4.00, 0, 1.00, "F3"  },
    { VK_F4,        5.00, 0, 1.00, "F4"  },
    { VK_F5,        6.50, 0, 1.00, "F5"  },
    { VK_F6,        7.50, 0, 1.00, "F6"  },
    { VK_F7,        8.50, 0, 1.00, "F7"  },
    { VK_F8,        9.50, 0, 1.00, "F8"  },
    { VK_F9,       11.00, 0, 1.00, "F9"  },
    { VK_F10,      12.00, 0, 1.00, "F10" },
    { VK_F11,      13.00, 0, 1.00, "F11" },
    { VK_F12,      14.00, 0, 1.00, "F12" },

    // ---------------- 数字行 ----------------
    { VK_OEM_3,     0.00, 1, 1.00, "`"    },
    { '1',          1.00, 1, 1.00, "1"    },
    { '2',          2.00, 1, 1.00, "2"    },
    { '3',          3.00, 1, 1.00, "3"    },
    { '4',          4.00, 1, 1.00, "4"    },
    { '5',          5.00, 1, 1.00, "5"    },
    { '6',          6.00, 1, 1.00, "6"    },
    { '7',          7.00, 1, 1.00, "7"    },
    { '8',          8.00, 1, 1.00, "8"    },
    { '9',          9.00, 1, 1.00, "9"    },
    { '0',         10.00, 1, 1.00, "0"    },
    { VK_OEM_MINUS, 11.00, 1, 1.00, "-"    },
    { VK_OEM_PLUS,  12.00, 1, 1.00, "="    },
    { VK_BACK,      13.00, 1, 2.00, "Back" },

    // ---------------- Tab 行 ----------------
    { VK_TAB,       0.00, 2, 1.50, "Tab" },
    { 'Q',          1.50, 2, 1.00, "Q"   },
    { 'W',          2.50, 2, 1.00, "W"   },
    { 'E',          3.50, 2, 1.00, "E"   },
    { 'R',          4.50, 2, 1.00, "R"   },
    { 'T',          5.50, 2, 1.00, "T"   },
    { 'Y',          6.50, 2, 1.00, "Y"   },
    { 'U',          7.50, 2, 1.00, "U"   },
    { 'I',          8.50, 2, 1.00, "I"   },
    { 'O',          9.50, 2, 1.00, "O"   },
    { 'P',         10.50, 2, 1.00, "P"   },
    { VK_OEM_4,    11.50, 2, 1.00, "["   },
    { VK_OEM_6,    12.50, 2, 1.00, "]"   },
    { VK_OEM_5,    13.50, 2, 1.50, "\\"  },

    // ---------------- Caps 行 ----------------
    { VK_CAPITAL,   0.00, 3, 1.75, "Caps"  },
    { 'A',          1.75, 3, 1.00, "A"     },
    { 'S',          2.75, 3, 1.00, "S"     },
    { 'D',          3.75, 3, 1.00, "D"     },
    { 'F',          4.75, 3, 1.00, "F"     },
    { 'G',          5.75, 3, 1.00, "G"     },
    { 'H',          6.75, 3, 1.00, "H"     },
    { 'J',          7.75, 3, 1.00, "J"     },
    { 'K',          8.75, 3, 1.00, "K"     },
    { 'L',          9.75, 3, 1.00, "L"     },
    { VK_OEM_1,    10.75, 3, 1.00, ";"     },
    { VK_OEM_7,    11.75, 3, 1.00, "'"     },
    { VK_RETURN,   12.75, 3, 2.25, "Enter" },

    // ---------------- Shift 行 ----------------
    { VK_LSHIFT,    0.00, 4, 2.25, "Shift" },
    { 'Z',          2.25, 4, 1.00, "Z"     },
    { 'X',          3.25, 4, 1.00, "X"     },
    { 'C',          4.25, 4, 1.00, "C"     },
    { 'V',          5.25, 4, 1.00, "V"     },
    { 'B',          6.25, 4, 1.00, "B"     },
    { 'N',          7.25, 4, 1.00, "N"     },
    { 'M',          8.25, 4, 1.00, "M"     },
    { VK_OEM_COMMA, 9.25, 4, 1.00, ","     },
    { VK_OEM_PERIOD,10.25, 4, 1.00, "."    },
    { VK_OEM_2,    11.25, 4, 1.00, "/"     },
    { VK_RSHIFT,   12.25, 4, 2.75, "Shift" },

    // ---------------- 底行 ----------------
    { VK_LCONTROL,  0.00, 5, 1.25, "Ctrl"  },
    { VK_LWIN,      1.25, 5, 1.25, "Win"   },
    { VK_LMENU,     2.50, 5, 1.25, "Alt"   },
    { VK_SPACE,     3.75, 5, 6.25, "Space" },
    { VK_RMENU,    10.00, 5, 1.25, "Alt"   },
    { VK_RWIN,     11.25, 5, 1.25, "Win"   },
    { VK_APPS,     12.50, 5, 1.25, "Menu"  },
    { VK_RCONTROL, 13.75, 5, 1.25, "Ctrl"  },

    // ---------------- 编辑键区 ----------------
    { VK_INSERT,   15.50, 1, 1.00, "Ins"  },
    { VK_HOME,     16.50, 1, 1.00, "Home" },
    { VK_PRIOR,    17.50, 1, 1.00, "PgUp" },
    { VK_DELETE,   15.50, 2, 1.00, "Del"  },
    { VK_END,      16.50, 2, 1.00, "End"  },
    { VK_NEXT,     17.50, 2, 1.00, "PgDn" },

    // ---------------- 方向键 ----------------
    { VK_UP,       16.50, 4, 1.00, "Up"    },
    { VK_LEFT,     15.50, 5, 1.00, "Left"  },
    { VK_DOWN,     16.50, 5, 1.00, "Down"  },
    { VK_RIGHT,    17.50, 5, 1.00, "Right" },
};

const int kNumKeys = int(sizeof(kKeys) / sizeof(kKeys[0]));

}  // namespace

// 次数 -> 颜色。t 是 0~1 的归一化热度。
// 一条暖橙色阶分五档，从"几乎不敲"的粉白一路到"敲爆了"的深砖红。
// 注意整条色阶的色相基本是钉死的（都在 15°~25° 这个暖橙区间），
// 只靠明度和饱和度拉开层次。之前那版是让色相从蓝跑到红，
// 虽然也是渐变，但跨了好几个色相，看着花。
QColor heatColor(double t)
{
    static const QColor ramp[5] = {
        QColor(0xFD, 0xF1, 0xEB),   // 几乎不敲
        QColor(0xF5, 0xC8, 0xB1),
        QColor(0xEF, 0xA0, 0x7A),
        QColor(0xE2, 0x70, 0x4A),
        QColor(0xA8, 0x40, 0x1A),   // 敲爆了
    };

    int idx = int(t * 5.0);
    if (idx < 0) idx = 0;
    if (idx > 4) idx = 4;
    return ramp[idx];
}

double heatNorm(quint64 c, quint64 maxC)
{
    if (c == 0 || maxC == 0)
        return 0.0;
    return std::log(1.0 + double(c)) / std::log(1.0 + double(maxC));
}

KeyHeatWidget::KeyHeatWidget(QWidget *parent)
    : QWidget(parent)
    , m_hook(nullptr)
{
    // 最小尺寸给得小一点：历史页要把这张图和"使用时间"上下摞在一起，
    // 热力图占太多最小高度的话，下面那块就没地方了。
    setMinimumSize(460, 180);
    setAutoFillBackground(false);
}

void KeyHeatWidget::setSource(KeyboardHook *hook)
{
    m_hook = hook;
    m_counts.clear();
    update();
}

void KeyHeatWidget::setCounts(const QVector<quint64> &counts)
{
    m_hook = nullptr;
    m_counts = counts;
    update();
}

// 两个数据源（实时钩子 / 一份固定数据）在这里合流，
// 画的时候不用关心当前看的是今天还是历史某天。
quint64 KeyHeatWidget::countOf(int vk) const
{
    if (m_hook)
        return m_hook->todayCount(vk);

    if (vk < 0 || vk >= m_counts.size())
        return 0;
    return m_counts.at(vk);
}

quint64 KeyHeatWidget::maxOf() const
{
    if (m_hook)
        return m_hook->todayMax();

    quint64 m = 0;
    for (int i = 0; i < m_counts.size(); ++i)
    {
        if (m_counts.at(i) > m)
            m = m_counts.at(i);
    }
    return m;
}

void KeyHeatWidget::refresh()
{
    update();
}

void KeyHeatWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const int    margin  = 16;
    const int    legendH = 30;

    const double availW = width() - 2.0 * margin;
    const double availH = height() - 2.0 * margin - legendH;
    if (availW <= 20 || availH <= 20)
        return;

    // 算出"一个标准键"有多大。取宽高两个方向里较小的那个，
    // 这样键帽永远是方的，窗口怎么拉都不会变形。
    const double unit = qMin(availW / kTotalUnits, availH / kTotalRows);
    const double kbW  = kTotalUnits * unit;
    const double kbH  = kTotalRows * unit;
    const double ox   = margin + (availW - kbW) / 2.0;
    const double oy   = margin + (availH - kbH) / 2.0;

    const quint64 maxC = maxOf();

    // 字号跟着键帽一起缩放。之前写死成 11px，键帽随窗口放大而字不动，
    // 结果窗口越大字显得越小，全屏之后根本看不清。
    // 下限保持 11px，保证窗口拖到最小时也不会比原来还小。
    QFont nameFont = font();
    nameFont.setPixelSize(qBound(11, int(unit * 0.28), 32));
    QFont numFont = font();
    numFont.setPixelSize(qBound(10, int(unit * 0.24), 28));

    const double gap = qMax(2.0, unit * 0.09);

    for (int i = 0; i < kNumKeys; ++i)
    {
        const KeyCell &k = kKeys[i];
        const quint64  c = countOf(k.vk);

        const QColor bg = heatColor(heatNorm(c, maxC));

        const QRectF r(ox + k.x * unit + gap * 0.5,
                       oy + k.y * unit + gap * 0.5,
                       k.w * unit - gap,
                       unit - gap);

        // 键帽画成圆角、不带边框，靠间隙来区分——跟参考图一致。
        // 圆角也得跟着 unit 缩放，不然全屏时 4px 的圆角压在 100px 的键帽上几乎看不出来。
        const double radius = qMax(3.0, unit * 0.12);
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(r, radius, radius);

        // 浅色档配深棕字、深色档配白字。深棕是暖调而不是纯黑，
        // 纯黑压在橙色上会显得很突兀。
        const int    lum = (bg.red() * 299 + bg.green() * 587 + bg.blue() * 114) / 1000;
        const QColor fg  = (lum > 150) ? QColor(0x6B, 0x3A, 0x26) : QColor(0xFF, 0xFF, 0xFF);
        p.setPen(fg);

        // 键名和次数分两行居中。文字要是比键帽还宽就临时缩一点，
        // 免得 "Shift" 这种长名字或者五六位的次数溢出键帽。
        const QString label  = QString::fromLatin1(k.label);
        const QString numStr = QString::number(c);
        const int     inner  = int(r.width()) - 6;

        QFont nf = nameFont;
        const QFontMetrics fmN(nf);
        const int twN = fmN.horizontalAdvance(label);
        if (twN > inner && twN > 0)
            nf.setPixelSize(qMax(8, nf.pixelSize() * inner / twN));
        p.setFont(nf);
        p.drawText(QRectF(r.x(), r.y() + r.height() * 0.06, r.width(), r.height() * 0.48),
                   Qt::AlignCenter, label);

        QFont cf = numFont;
        const QFontMetrics fmC(cf);
        const int twC = fmC.horizontalAdvance(numStr);
        if (twC > inner && twC > 0)
            cf.setPixelSize(qMax(8, cf.pixelSize() * inner / twC));
        p.setFont(cf);
        p.drawText(QRectF(r.x(), r.y() + r.height() * 0.50, r.width(), r.height() * 0.46),
                   Qt::AlignCenter, numStr);
    }

    // ---- 底部的颜色图例：五档色块硬拼起来，跟参考图一样是分档的，
    //      用渐变反而会让人以为颜色是连续过渡的 ----
    const double lgW = qBound(180.0, kbW * 0.28, 360.0);
    const double lgH = qMax(10.0, unit * 0.17);
    const double lgX = (width() - lgW) / 2.0;
    const double lgY = height() - margin - lgH;

    const double segW = lgW / 5.0;
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 5; ++i)
    {
        p.setBrush(heatColor((i + 0.5) / 5.0));
        p.drawRect(QRectF(lgX + i * segW, lgY, segW, lgH));
    }

    QFont lf = font();
    lf.setPixelSize(qBound(11, int(unit * 0.22), 18));
    p.setFont(lf);
    p.setPen(QColor(0x8A, 0x5A, 0x48));
    p.drawText(QRectF(lgX - 100, lgY - 6, 94, lgH + 12),
               Qt::AlignRight | Qt::AlignVCenter, QString("几乎不敲"));
    p.drawText(QRectF(lgX + lgW + 6, lgY - 6, 94, lgH + 12),
               Qt::AlignLeft | Qt::AlignVCenter, QString("敲爆了"));
}
