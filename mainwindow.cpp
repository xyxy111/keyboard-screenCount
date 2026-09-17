#include "mainwindow.h"
#include "apptracker.h"
#include "appweeks.h"
#include "keyboardhook.h"
#include "keyboardpage.h"
#include "historypage.h"
#include "timepage.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMargins>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

// 数据放在 exe 旁边的"历史数据"文件夹里，一周一个文件，文件名带上日期区间，
// 比如 keyheat-2026-09-14_2026-09-20.dat。关掉程序自动存，下次打开自动读回来。
static QString dataDir()
{
    return historyDir(QCoreApplication::applicationDirPath());
}

// 程序图标：拿 QPainter 现画一个 32x32 的小键盘，省得带资源文件。
// 配色跟热力图那套暖橙保持一致。
static QIcon makeAppIcon()
{
    QPixmap pm(32, 32);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    p.setBrush(QColor(0xA8, 0x40, 0x1A));
    p.drawRoundedRect(QRectF(2.0, 7.0, 28.0, 18.0), 3.5, 3.5);

    p.setBrush(QColor(0xFD, 0xF1, 0xEB));
    for (int r = 0; r < 3; ++r)
    {
        for (int c = 0; c < 5; ++c)
            p.drawRoundedRect(QRectF(4.5 + c * 5.0, 10.5 + r * 4.5, 3.6, 3.0), 1.0, 1.0);
    }
    return QIcon(pm);
}

// 顶上那排页面切换按钮。默认那套 Windows 标签又方又硬，跟这个界面的暖色扁平风
// 不搭，所以用样式表重画成一排圆角药丸，选中的那个填主色。
//
// 这里用普通按钮而不是 QTabWidget：QTabBar 的标签是"子控件"，给子控件设
// font-size 的时候，算标签宽度用的是控件字体、画字用的是样式表字体，两边对不上，
// 字会被裁掉一截（"键盘热力图"只剩"盘热力"）。按钮是真正的控件，样式表里的字号
// 会落到控件字体上，算宽度和画字用的是同一个，不会出这事。
//
// 尺寸也干脆不进样式表：样式表里写死的 px 是死数，而字体大小是会跟着屏幕缩放比
// 变的。字号一放大、内边距还是那个死数，字就容易顶出去。这里改成用 sizeHint()
// 量出文字本身的尺寸再加一圈——sizeHint 走的是逻辑像素，Qt 会按缩放比正确放大。
static QString navStyle()
{
    return "QPushButton {"
           "  background: #F2ECE7;"
           "  color: #6B5A50;"
           "  border: none;"
           "  border-radius: 10px;"
           "}"
           "QPushButton:hover { background: #E8DED6; }"
           "QPushButton:checked { background: #A8401A; color: #FFFFFF; }";
}

// 缩小面板底下那个"放大"。它是缩小状态下唯一的操作，所以填主色，
// 跟顶栏那一排浅色药丸区分开——整块面板都是淡淡的，得有个落点。
static QString primaryPillStyle()
{
    return "QPushButton {"
           "  background: #A8401A;"
           "  color: #FFFFFF;"
           "  border: none;"
           "  border-radius: 10px;"
           "}"
           "QPushButton:hover { background: #8F3515; }"
           "QPushButton:pressed { background: #77290F; }";
}

// 四位数往上加千分位。手写一遍而不用 QLocale：QLocale 给什么分隔符
// 取决于系统区域设置，这里就一个中文工具，逗号是确定的。
static QString commaNum(quint64 n)
{
    const QString s = QString::number(n);
    QString out;
    for (int i = 0; i < s.size(); ++i)
    {
        if (i > 0 && (s.size() - i) % 3 == 0)
            out += QLatin1Char(',');
        out += s.at(i);
    }
    return out;
}

// 缩小面板的左右内边距。上面那张卡片和下面三行的网格必须用同一个值，
// 不然卡片里的"今天"和网格里的"本周"左右对不齐。
static const int kMiniPad = 12;

// 缩小面板上的字号。这里走 QFont 而不是样式表里的 font-size：
// 样式表的字号要等控件被 polish 之后才落到控件字体上，而面板平时是藏着的，
// 那会儿 sizeHint 会按默认字体算。QFont 是立刻生效的，updateMini() 里
// 用 fontMetrics 量文字宽度才量得准。
static QFont miniFont(int px, bool bold)
{
    QFont f;
    f.setPixelSize(px);
    f.setBold(bold);
    return f;
}

// 药丸按钮的公共设置：样式、字号、按 sizeHint 算出来的最小尺寸。
// 切页那三个和"缩小 / 放大"都是这个路子，只有字号和内边距的松紧不一样。
static void setupPill(QPushButton *b, int pixelSize, int padX, int padY)
{
    b->setFocusPolicy(Qt::NoFocus);   // 钩子是全局的，界面上的东西都别抢焦点
    b->setCursor(Qt::PointingHandCursor);
    b->setStyleSheet(navStyle());

    QFont f = b->font();
    f.setPixelSize(pixelSize);
    b->setFont(f);

    const QSize hint = b->sizeHint();
    b->setMinimumSize(hint.width() + padX, hint.height() + padY);
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_hook(nullptr)
    , m_tracker(nullptr)
    , m_stack(nullptr)
    , m_pageKeyboard(nullptr)
    , m_pageTime(nullptr)
    , m_pageHistory(nullptr)
    , m_topBar(nullptr)
    , m_btnMini(nullptr)
    , m_miniBar(nullptr)
    , m_miniGrid(nullptr)
    , m_miniHeroRow(nullptr)
    , m_btnRestore(nullptr)
    , m_rootLayout(nullptr)
    , m_mini(false)
    , m_fullMaxed(false)
    , m_chkTop(nullptr)
    , m_timer(nullptr)
    , m_saveTimer(nullptr)
    , m_lastSavedKeys(0)
    , m_lastSavedApps(0)
{
    for (int i = 0; i < 4; ++i)
    {
        m_miniKey[i] = nullptr;
        m_miniVal[i] = nullptr;
    }

    m_hook    = new KeyboardHook(dataDir(), this);
    m_tracker = new AppTracker(dataDir(), this);

    // 先把上次的数据读回来，再建界面，这样一打开就能看到历史热力图
    m_hook->load();
    m_tracker->load();
    m_lastSavedKeys = m_hook->allTotal();
    m_lastSavedApps = m_tracker->allActive();

    buildUi();

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &MainWindow::onTick);
    m_timer->start(500);

    // 定时落盘。这个工具可能开着好几天，光靠"退出时保存"太脆——
    // 断电或者崩一次，攒了一整天的数据就没了。跨周的时候也是靠它
    // 保证上一周在盘上是完整的。
    m_saveTimer = new QTimer(this);
    connect(m_saveTimer, &QTimer::timeout, this, &MainWindow::onAutoSave);
    m_saveTimer->start(60000);

    const bool started = m_hook->start();
    if (started)
        m_tracker->start();
    else
    {
        QMessageBox::warning(this, "提示",
                             "全局键盘钩子没装上，多半是被安全软件拦了。\n"
                             "程序还能看历史数据，但记录不到新按键。");
    }
}

MainWindow::~MainWindow()
{
}

void MainWindow::buildUi()
{
    QWidget *central = new QWidget(this);

    QVBoxLayout *root = new QVBoxLayout(central);
    root->setContentsMargins(12, 10, 12, 12);
    root->setSpacing(10);
    m_rootLayout = root;   // 缩小时要问它上下边距，见 setMini

    // ---------------- 三个页面 ----------------
    m_pageKeyboard = new KeyboardPage(m_hook, central);
    m_pageTime     = new TimePage(m_tracker, central);
    m_pageHistory  = new HistoryPage(m_hook, m_tracker, central);

    m_stack = new QStackedWidget(central);
    m_stack->addWidget(m_pageKeyboard);
    m_stack->addWidget(m_pageTime);
    m_stack->addWidget(m_pageHistory);

    // ---------------- 顶上一排：切页 + 窗口置顶 + 缩小 ----------------
    // 记录是常开的，所以这里没有开始 / 暂停 / 清空 / 存盘按钮——都自动做了。
    //
    // 整行包在一个 QWidget 里，而不是直接往 root 上加 QHBoxLayout：
    // 缩小时要把这一整行藏掉，而 QLayout 本身没有 setVisible。
    m_topBar = new QWidget(central);

    QHBoxLayout *bar = new QHBoxLayout(m_topBar);
    bar->setContentsMargins(0, 0, 0, 0);
    bar->setSpacing(6);

    QButtonGroup *group = new QButtonGroup(m_topBar);
    group->setExclusive(true);

    const char *navText[3] = { "键盘热力图", "时间分布", "历史记录" };
    for (int i = 0; i < 3; ++i)
    {
        QPushButton *b = new QPushButton(navText[i], m_topBar);
        b->setCheckable(true);
        setupPill(b, 15, 52, 18);

        m_nav.append(b);
        group->addButton(b, i);
        bar->addWidget(b);
    }
    m_nav.at(0)->setChecked(true);

    // 置顶开关放最右边，状态记在配置里，下次打开还是上次的选择
    QSettings settings("KeyHeat", "KeyHeatTool");
    const bool topMost = settings.value("topMost", false).toBool();

    m_chkTop = new QCheckBox("窗口置顶", m_topBar);
    m_chkTop->setChecked(topMost);   // 必须在 connect 之前调，否则会白触发一次槽
    m_chkTop->setFocusPolicy(Qt::NoFocus);
    m_chkTop->setStyleSheet("font-size: 14px;");

    m_btnMini = new QPushButton("缩小", m_topBar);
    m_btnMini->setCheckable(true);
    setupPill(m_btnMini, 14, 30, 12);

    bar->addStretch();
    bar->addWidget(m_chkTop);
    bar->addWidget(m_btnMini);

    // ---------------- 缩小后那个小面板 ----------------
    // 顶上"今天"那一格单独拎出来做成一块高亮卡片（大号主色数字），下面三行小字辅助，
    // 底下一条"放大"。数字全部来自 KeyboardPage::stats()，跟热力图底下那行是同一份，
    // 不在这儿重算。
    m_miniBar = new QWidget(central);

    QVBoxLayout *miniRoot = new QVBoxLayout(m_miniBar);
    miniRoot->setContentsMargins(0, 0, 0, 0);
    miniRoot->setSpacing(9);

    // 卡片用 QFrame 而不是 QWidget：QWidget 直接用样式表设 background 是不画的
    // （要么加 WA_StyledBackground，要么就换个能画的类）。QFrame 本来就支持。
    QFrame *hero = new QFrame(m_miniBar);
    hero->setObjectName("miniHero");
    hero->setStyleSheet("#miniHero { background: #F9EDE5; border-radius: 10px; }");

    QHBoxLayout *heroRow = new QHBoxLayout(hero);
    heroRow->setContentsMargins(kMiniPad, 8, kMiniPad, 8);
    heroRow->setSpacing(10);
    m_miniHeroRow = heroRow;   // 算面板宽度时要跟着调右内边距，见 updateMini()

    m_miniKey[0] = new QLabel("今天", hero);
    m_miniKey[0]->setStyleSheet("color: #A8401A;");
    m_miniKey[0]->setFont(miniFont(13, false));

    m_miniVal[0] = new QLabel("—", hero);
    m_miniVal[0]->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_miniVal[0]->setTextFormat(Qt::RichText);   // 数字大、后面那个"次"要小一号
    m_miniVal[0]->setStyleSheet("color: #A8401A;");
    m_miniVal[0]->setFont(miniFont(22, true));

    // 标签沉到基线附近，跟大数字视觉上对齐（不然小字会飘在数字顶上）
    heroRow->addWidget(m_miniKey[0], 0, Qt::AlignBottom);
    heroRow->addStretch();
    heroRow->addWidget(m_miniVal[0], 0, Qt::AlignBottom);

    // 下面三行：灰色小标题 + 深色数值，字号比上面小一号。
    // 左右边距跟上面那张卡片保持一致（14），"今天"和"本周"这些标签才能左对齐。
    QGridLayout *grid = new QGridLayout;
    grid->setContentsMargins(kMiniPad, 0, kMiniPad, 0);
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(8);
    // 这里**不能**给数值那一列设 stretch。面板比内容宽的时候，多出来的宽度会全落到
    // 这一列上，而数值是右对齐的，于是数字被推到贴着右边——数据一少就特别明显，
    // 看着像"文字全跑到右边去了"。列宽由 updateMini() 按文字长度定死，多余的白边
    // 留在面板右边（miniBar 是靠左摆的，见下面 addWidget）。
    m_miniGrid = grid;   // 面板宽度是按这个网格算的，见 updateMini()

    // 三行固定顺序，跟 updateMini() 里 [1]~[3] 一一对应。
    const char *keyText[3] = { "本周", "本次", "今天最热" };

    for (int i = 0; i < 3; ++i)
    {
        const int slot = i + 1;   // 数组第 0 格被上面那张卡片占了

        m_miniKey[slot] = new QLabel(keyText[i], m_miniBar);
        m_miniKey[slot]->setStyleSheet("color: #9A8C82;");
        m_miniKey[slot]->setFont(miniFont(12, false));

        m_miniVal[slot] = new QLabel("—", m_miniBar);
        m_miniVal[slot]->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_miniVal[slot]->setStyleSheet("color: #4A372E;");
        m_miniVal[slot]->setFont(miniFont(13, true));

        grid->addWidget(m_miniKey[slot], i, 0);
        grid->addWidget(m_miniVal[slot], i, 1);
    }

    m_btnRestore = new QPushButton("放大", m_miniBar);
    setupPill(m_btnRestore, 14, 30, 12);
    m_btnRestore->setStyleSheet(primaryPillStyle());   // 覆盖掉 setupPill 里的浅色药丸样式

    miniRoot->addWidget(hero);
    miniRoot->addLayout(grid);
    miniRoot->addWidget(m_btnRestore);

    // 面板的宽度不在这儿定，是 updateMini() 按当前文字长度算完再设的
    // （布局自己报的最小宽度会漏掉数值列，见那边注释）。
    m_miniBar->setVisible(false);

    root->addWidget(m_topBar);
    root->addWidget(m_stack, 1);
    // 靠左摆：面板宽度是 updateMini() 按内容算的，可能比窗口窄（窗口有最小宽度下限，
    // 不然标题栏放不下"使用统计"）。窄出来的那截留在右边当白边，不要让它撑开内容。
    root->addWidget(m_miniBar, 0, Qt::AlignLeft);

    setCentralWidget(central);

    // 历史页要在一屏里塞下日期条 + 热力图 + 时间线 + 排行条，窗口开大点才不挤。
    // 字号抬上来之后这个下限也跟着涨了，所以比之前再大一圈。
    resize(1180, 860);
    setWindowTitle("使用统计");
    setWindowIcon(makeAppIcon());

    // 窗口这会儿还没显示，直接改标志就行，不用走 setWindowFlags 那套重建流程
    if (topMost)
        setWindowFlags(windowFlags() | Qt::WindowStaysOnTopHint);

    connect(group, static_cast<void (QButtonGroup::*)(int)>(&QButtonGroup::buttonClicked),
            this, &MainWindow::onNavClicked);
    connect(m_chkTop, &QCheckBox::toggled, this, &MainWindow::onTopMostToggled);

    // 顶栏那个是可选中按钮，状态一变就切；面板上那个是"点了就放大"，所以接 clicked。
    connect(m_btnMini,    &QPushButton::toggled, this, &MainWindow::onMiniToggled);
    connect(m_btnRestore, &QPushButton::clicked, this, &MainWindow::onRestoreClicked);
}

// 把键盘页那几个数字填进小面板。第 0 格是上面那张高亮卡片（今天），
// 下面三格跟 buildUi() 里 keyText[] 的顺序一一对应。
void MainWindow::updateMini()
{
    const KeyStats s = m_pageKeyboard->stats();

    // 卡片里数字大、单位小，用富文本让"次"缩回去。
    m_miniVal[0]->setText(QString("%1 <span style='font-size:12px'>次</span>")
                          .arg(commaNum(s.today)));
    m_miniVal[1]->setText(QString("%1 次 / %2 天").arg(commaNum(s.week)).arg(s.weekDays));
    m_miniVal[2]->setText(QString("%1 次 · %2 · %3 次/分")
                          .arg(commaNum(s.session))
                          .arg(s.sessionDur)
                          .arg(s.perMinute));
    m_miniVal[3]->setText(s.hotCount > 0 ? QString("%1 %2").arg(s.hotKey).arg(commaNum(s.hotCount))
                                         : QString("—"));

    // ---- 面板宽度 ----
    // 这一段必须自己量，两条都不能交给布局：
    //   1) QLabel 报的最小宽度比实际渲染宽度小一两像素，面板一收窄，开头的字正好
    //      被裁掉（"0 次 · 00:07 · 0 次/分"变成"次 · 00:07 · 0 次/分"）；
    //   2) setFixedSize(layout->minimumSize()) 会把数值那一列整个漏掉。
    // 字号是 QFont 设的，fontMetrics 量出来是准的；sizeHint 也一起取，取大的那个。

    // 数值列：当前最长的那条数值
    int valW = 0;
    for (int i = 1; i < 4; ++i)
    {
        const QFontMetrics fm(m_miniVal[i]->font());
        valW = qMax(valW, fm.horizontalAdvance(m_miniVal[i]->text()));
        valW = qMax(valW, m_miniVal[i]->sizeHint().width());
    }
    valW += 4;
    valW = ((valW + 3) / 4) * 4;   // 取整到 4 的倍数，省得位数一变面板就跟着抽一下

    // 标签列：最长的那个标签
    int keyW = 0;
    for (int i = 1; i < 4; ++i)
    {
        const QFontMetrics fm(m_miniKey[i]->font());
        keyW = qMax(keyW, fm.horizontalAdvance(m_miniKey[i]->text()));
        keyW = qMax(keyW, m_miniKey[i]->sizeHint().width());
    }

    const int kPad = kMiniPad;   // 跟上面那张卡片一致，标签才对得齐
    const int hsp  = m_miniGrid->horizontalSpacing();

    // 面板宽度 = 内容宽度，但不小于 210——再窄窗口标题"使用统计"会被系统裁成"使用统…"。
    const int contentW = kPad + keyW + hsp + valW + kPad;
    const int barW     = qMax(contentW, 210);
    const int slack    = barW - contentW;   // 多出来的宽度，全部当右边白边

    // ★ 关键：数值那一列**不能**去分这些多出来的宽度。数值是右对齐的，列一宽，
    // 数字就被推到贴着面板右边，看着像"数据全跑到右边去了"，连底下的"放大"按钮
    // （宽度跟着面板走）也一起往右撑。所以把 slack 加到右内边距上，文字整体靠左。
    m_miniGrid->setContentsMargins(kPad, 0, kPad + slack, 0);
    m_miniGrid->setColumnMinimumWidth(1, valW);

    // 上面那张卡片的右内边距得跟着一起挪，不然卡片里的数字和下面三行的数值对不齐。
    m_miniHeroRow->setContentsMargins(kPad, 8, kPad + slack, 8);

    m_miniBar->setFixedWidth(barW);

    // 数据变长（位数多了）会让面板变宽。窗口是固定尺寸的，不跟着调的话面板会撑出
    // 窗口外面，表现就是"数据一路往右跑"。所以这里同步一下。
    if (m_mini && m_miniBar->isVisible())
    {
        const QSize ms = m_rootLayout->minimumSize();
        const QSize want(qMax(ms.width(), 234), ms.height());   // 234 = 210 + 左右边距
        if (size() != want)
            setFixedSize(want);
    }
}

void MainWindow::onNavClicked(int index)
{
    m_stack->setCurrentIndex(index);
    onTick();   // 切页的时候立刻刷一下，别干等下一个 500 毫秒
}

void MainWindow::onTick()
{
    // 缩小之后界面上只剩那个小面板，所以固定刷键盘页；
    // 另外两页这会儿根本看不见，刷了也是白算。
    if (m_mini)
    {
        m_pageKeyboard->refresh();
        updateMini();
        return;
    }

    // 只刷当前显示的那一页。看不见的页刷新纯属白算，
    // 历史页还要重排最常按、重算时间线，更没必要陪跑。
    switch (m_stack->currentIndex())
    {
    case 0:  m_pageKeyboard->refresh(); break;
    case 1:  m_pageTime->refresh();     break;
    case 2:  m_pageHistory->refresh();  break;
    default: break;
    }
}

void MainWindow::onTopMostToggled(bool on)
{
    QSettings settings("KeyHeat", "KeyHeatTool");
    settings.setValue("topMost", on);

    // 改窗口标志会让 Qt 把原生窗口销毁重建，位置和最大化状态都会丢，
    // 所以先记下来，重新 show 之后还原回去。
    const QRect geo   = geometry();
    const bool  maxed = isMaximized();

    Qt::WindowFlags f = windowFlags();
    f.setFlag(Qt::WindowStaysOnTopHint, on);
    setWindowFlags(f);
    show();

    if (maxed)
        showMaximized();
    else
        setGeometry(geo);
}

void MainWindow::onMiniToggled(bool on)
{
    setMini(on);
}

void MainWindow::onRestoreClicked()
{
    // 面板上那个"放大"。按钮本身不是可选中的，状态以 m_btnMini 为准，
    // 这里只负责把它翻回去，setChecked 会带着 m_mini 一起同步。
    if (m_btnMini->isChecked())
        m_btnMini->setChecked(false);
    else
        setMini(false);
}

// 缩小 / 恢复。
//
// 缩小之后界面上只剩一个小面板：几行"标题 + 数值"竖着排，底下一条"放大"。
// 切页药丸、置顶勾选框、三个页面全部藏起来，窗口也跟着收成面板那么大。
//
// 记录本身不受影响——钩子和采样定时器都在数据模块自己的手里，跟界面显示无关。
void MainWindow::setMini(bool on)
{
    if (m_mini == on)
        return;

    // 先记下来。下面 setChecked 会再触发一次本函数，靠这句挡住递归。
    m_mini = on;

    // 两个按钮是一件事的两面。顶栏那个是可选中按钮（显示"现在缩着"），
    // 面板上那个是一次性动作，所以只有前者需要同步状态。
    if (m_btnMini->isChecked() != on)
        m_btnMini->setChecked(on);

    if (on)
    {
        // 尺寸要在动任何东西之前量，那会儿还是原样
        m_fullMaxed = isMaximized();
        m_fullSize  = size();
    }

    m_topBar->setVisible(!on);
    m_stack->setVisible(!on);
    m_miniBar->setVisible(on);

    // 先把上一次设的尺寸限制解开，不然 setFixedSize 设过的值会卡住不放
    setMinimumSize(0, 0);
    setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);

    if (on)
    {
        // 最大化的窗口不认 setFixedSize，得先还原。updateMini() 里会设固定尺寸，
        // 所以这步必须在它前面。
        if (m_fullMaxed)
            showNormal();

        // 先把数字填上再量尺寸：面板的大小是按内容算的。
        // updateMini() 自己会调 setFixedSize（它同时负责数据变长时的同步）。
        m_pageKeyboard->refresh();
        updateMini();
    }
    else
    {
        if (m_fullMaxed)
            showMaximized();
        else
            resize(m_fullSize);
    }
}

bool MainWindow::saveToDisk()
{
    // 存哪儿由两个数据类自己决定（当前这一周的那个文件），外面不用管路径。
    const bool keysOk = m_hook->save();
    const bool appsOk = m_tracker->save();

    m_lastSavedKeys = m_hook->allTotal();
    m_lastSavedApps = m_tracker->allActive();
    return keysOk && appsOk;
}

void MainWindow::onAutoSave()
{
    // 数据没变就别重复写盘了。两块各自判断，但一起写——
    // 写两次反而多一次文件开关。
    if (m_hook->allTotal() != m_lastSavedKeys || m_tracker->allActive() != m_lastSavedApps)
        saveToDisk();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // 关窗口就是退出：存一次盘，把钩子和采样定时器停掉，再正常关。
    saveToDisk();
    m_hook->stop();
    m_tracker->stop();
    QMainWindow::closeEvent(event);
}
