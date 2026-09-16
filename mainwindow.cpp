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
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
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

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_hook(nullptr)
    , m_tracker(nullptr)
    , m_stack(nullptr)
    , m_pageKeyboard(nullptr)
    , m_pageTime(nullptr)
    , m_pageHistory(nullptr)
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

    // ---------------- 三个页面 ----------------
    m_pageKeyboard = new KeyboardPage(m_hook, central);
    m_pageTime     = new TimePage(m_tracker, central);
    m_pageHistory  = new HistoryPage(m_hook, m_tracker, central);

    m_stack = new QStackedWidget(central);
    m_stack->addWidget(m_pageKeyboard);
    m_stack->addWidget(m_pageTime);
    m_stack->addWidget(m_pageHistory);

    // ---------------- 顶上一排：切页 + 窗口置顶 ----------------
    // 记录是常开的，所以这里没有开始 / 暂停 / 清空 / 存盘按钮——都自动做了。
    QHBoxLayout *bar = new QHBoxLayout;
    bar->setSpacing(6);

    QButtonGroup *group = new QButtonGroup(central);
    group->setExclusive(true);

    const char *navText[3] = { "键盘热力图", "时间分布", "历史记录" };
    for (int i = 0; i < 3; ++i)
    {
        QPushButton *b = new QPushButton(navText[i], central);
        b->setCheckable(true);
        b->setFocusPolicy(Qt::NoFocus);   // 钩子是全局的，界面上的东西都别抢焦点
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(navStyle());

        QFont f = b->font();
        f.setPixelSize(15);
        b->setFont(f);

        // 在"文字本身要多大"的基础上再加一圈，药丸才不挤。sizeHint 是逻辑像素。
        const QSize hint = b->sizeHint();
        b->setMinimumSize(hint.width() + 52, hint.height() + 18);

        m_nav.append(b);
        group->addButton(b, i);
        bar->addWidget(b);
    }
    m_nav.at(0)->setChecked(true);

    // 置顶开关放最右边，状态记在配置里，下次打开还是上次的选择
    QSettings settings("KeyHeat", "KeyHeatTool");
    const bool topMost = settings.value("topMost", false).toBool();

    m_chkTop = new QCheckBox("窗口置顶", central);
    m_chkTop->setChecked(topMost);   // 必须在 connect 之前调，否则会白触发一次槽
    m_chkTop->setFocusPolicy(Qt::NoFocus);
    m_chkTop->setStyleSheet("font-size: 14px;");

    bar->addStretch();
    bar->addWidget(m_chkTop);

    root->addLayout(bar);
    root->addWidget(m_stack, 1);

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
}

void MainWindow::onNavClicked(int index)
{
    m_stack->setCurrentIndex(index);
    onTick();   // 切页的时候立刻刷一下，别干等下一个 500 毫秒
}

void MainWindow::onTick()
{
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
