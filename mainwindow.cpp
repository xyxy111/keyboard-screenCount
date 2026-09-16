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
    , m_miniLabel(nullptr)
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

    // ---------------- 缩小后那条窄条 ----------------
    // 只剩键盘那行统计 + 一个"放大"按钮。文字跟键盘页是同一份（statsText()），
    // 不在这儿重新拼一遍，省得两边哪天对不上。
    m_miniBar = new QWidget(central);

    QHBoxLayout *mini = new QHBoxLayout(m_miniBar);
    mini->setContentsMargins(0, 0, 0, 0);
    mini->setSpacing(10);

    m_miniLabel = new QLabel(m_miniBar);
    QFont miniFont = m_miniLabel->font();
    miniFont.setPixelSize(14);
    m_miniLabel->setFont(miniFont);
    m_miniLabel->setTextInteractionFlags(Qt::NoTextInteraction);

    m_btnRestore = new QPushButton("放大", m_miniBar);
    setupPill(m_btnRestore, 14, 30, 12);

    mini->addWidget(m_miniLabel, 1);
    mini->addWidget(m_btnRestore);

    m_miniBar->setVisible(false);

    root->addWidget(m_topBar);
    root->addWidget(m_stack, 1);
    root->addWidget(m_miniBar);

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

    // 顶栏那个是可选中按钮，状态一变就切；窄条上那个是"点了就放大"，所以接 clicked。
    connect(m_btnMini,    &QPushButton::toggled, this, &MainWindow::onMiniToggled);
    connect(m_btnRestore, &QPushButton::clicked, this, &MainWindow::onRestoreClicked);
}

void MainWindow::onNavClicked(int index)
{
    m_stack->setCurrentIndex(index);
    onTick();   // 切页的时候立刻刷一下，别干等下一个 500 毫秒
}

void MainWindow::onTick()
{
    // 缩小之后界面上只剩键盘那一行，所以固定刷键盘页；
    // 另外两页这会儿根本看不见，刷了也是白算。
    if (m_mini)
    {
        m_pageKeyboard->refresh();
        m_miniLabel->setText(m_pageKeyboard->statsText());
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
    // 窄条上那个"放大"。按钮本身不是可选中的，状态以 m_btnMini 为准，
    // 这里只负责把它翻回去，setChecked 会带着 m_mini 一起同步。
    if (m_btnMini->isChecked())
        m_btnMini->setChecked(false);
    else
        setMini(false);
}

// 缩小 / 恢复。
//
// 缩小之后界面上只剩一条窄条：键盘那行统计 + 一个"放大"按钮。
// 切页药丸、置顶勾选框、三个页面全部藏起来，窗口高度也跟着收紧成一条。
//
// 记录本身不受影响——钩子和采样定时器都在数据模块自己的手里，跟界面显示无关。
void MainWindow::setMini(bool on)
{
    if (m_mini == on)
        return;

    // 先记下来。下面 setChecked 会再触发一次本函数，靠这句挡住递归。
    m_mini = on;

    // 两个按钮是一件事的两面。顶栏那个是可选中按钮（显示"现在缩着"），
    // 窄条上那个是一次性动作，所以只有前者需要同步状态。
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

    // 先把上一次设的高度限制解开，不然 setFixedHeight 设过的值会卡住不放
    setMinimumHeight(0);
    setMaximumHeight(QWIDGETSIZE_MAX);

    if (on)
    {
        // 先把文字刷出来再量高度：窄条的高度是按内容算的
        m_pageKeyboard->refresh();
        m_miniLabel->setText(m_pageKeyboard->statsText());

        if (m_fullMaxed)
            showNormal();   // 最大化的窗口不认 setFixedHeight

        // 窄条要多高，交给布局自己算。
        //
        // 手算这条路走过，两个坑：一是控件从建出来就一直藏着没显示过，样式表还没
        // "落到"它身上，sizeHint 给的是假值（按钮报 14，实际要 50）；二是
        // QWidget::contentsMargins() 在这儿取不到布局的边距（实测返回全 0）。
        // 布局的 minimumSize() 把内边距、字号、按钮尺寸全算进去了，而且会自动
        // 忽略藏起来的控件（顶栏和三个页面这会儿都是隐藏的），直接用最省事。
        const int h = m_rootLayout->minimumSize().height();
        setFixedHeight(h);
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
