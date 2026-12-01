// Distributed under the MIT software license, see the accompanying file COPYING.
#include "coinface.h"

#include <QApplication>
#include <QFontMetricsF>
#include <QEventLoop>
#include <QAbstractItemView>
#include <QButtonGroup>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QImage>
#include <QHeaderView>
#include <QFileDialog>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QStyle>
#include <QTabBar>
#include <QTableView>
#include <QTextEdit>
#include <QTabWidget>
#include <QPointer>
#include <QProgressBar>
#include <QScrollArea>
#include <QStackedWidget>
#include <QLabel>
#include <QLineF>
#include <cmath>
#include <QMainWindow>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QSettings>
#include <QShortcut>
#include <QToolButton>
#include <QTextBrowser>
#include <QTextLayout>
#include <QWindow>
#include <QtMath>

namespace {
const int DESIGN = CoinArtwork::DIAMETER;
constexpr qreal INNER_RING_RADIUS = 270;

QRect visibleArtworkBounds(const QPixmap& artwork)
{
    const QImage pixels = artwork.toImage().convertToFormat(QImage::Format_ARGB32);
    QRect bounds;
    for (int y = 0; y < pixels.height(); ++y) {
        const auto* row = reinterpret_cast<const QRgb*>(pixels.constScanLine(y));
        for (int x = 0; x < pixels.width(); ++x) {
            if (qAlpha(row[x]) >= 128)
                bounds |= QRect(x, y, 1, 1);
        }
    }
    return bounds;
}


template <typename Text>
qreal advance(const QFontMetricsF& metrics, const Text& text)
{
#if QT_VERSION >= QT_VERSION_CHECK(5, 11, 0)
    return metrics.horizontalAdvance(text);
#else
    return metrics.width(text);
#endif
}

void circle(QPainter& painter, qreal radius, const QBrush& brush)
{
    painter.setBrush(brush);
    painter.drawEllipse(QPointF(), radius, radius);
}
}

void CoinArtwork::paintBackground(QPainter& painter)
{
    painter.setPen(Qt::NoPen);
    QLinearGradient metal(0, -320, 0, 320);
    metal.setColorAt(0, QColor("#fae0aa"));
    metal.setColorAt(.25, QColor("#a36747"));
    metal.setColorAt(.67, QColor("#573021"));
    metal.setColorAt(1, QColor("#c08d61"));
    circle(painter, 319, metal);
    circle(painter, 313, QColor("#49291e"));
    circle(painter, 310, metal);
    circle(painter, INNER_RING_RADIUS, QColor("#d9a478"));
    circle(painter, 267, QColor("#39211c"));
    QRadialGradient face(QPointF(0, -115), 460);
    face.setColorAt(0, QColor("#3c2b25"));
    face.setColorAt(.68, QColor("#251d1c"));
    face.setColorAt(1, QColor("#161213"));
    circle(painter, 263, face);
}

void CoinArtwork::paintFace(QPainter& painter, const QRect& bounds)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(bounds.width() / 2., bounds.height() / 2.);
    const qreal scale = bounds.width() / qreal(DIAMETER);
    painter.scale(scale, scale);
    paintBackground(painter);
    painter.restore();
}

void CoinArtwork::configureWindow(QWidget& window, int diameter)
{
    window.setAttribute(Qt::WA_TranslucentBackground);
    window.setFixedSize(diameter, diameter);
    window.setMask(QRegion(window.rect(), QRegion::Ellipse));
}

int CoinArtwork::screenDiameter(const QScreen& screen)
{
    // Geometry and widget sizes share Qt's device-independent coordinate system.
    const QRect area = screen.availableGeometry();
    const qreal dpr = screen.devicePixelRatio();
    const int nativeDiameter = qRound(area.height() * dpr * .9);
    return qMin(area.width(), qRound(nativeDiameter / dpr));
}

QScrollArea* CoinArtwork::scrollPage(QWidget* widget)
{
    auto* scroll = new QScrollArea;
    scroll->setCursor(Qt::ArrowCursor);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    scroll->viewport()->setBackgroundRole(QPalette::Window);
    widget->setBackgroundRole(QPalette::Window);
    scroll->setWidget(widget);
    widget->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);
    return scroll;
}

QRect CoinArtwork::safeBand(int diameter, qreal top, qreal bottom)
{
    // Keep the controls inset from the edge of the coin face.
    const qreal radius = diameter * 238.0 / DESIGN;
    const qreal offset = diameter * qMax(qAbs(top - .5), qAbs(bottom - .5));
    const int halfChord = qFloor(qSqrt(qMax(qreal(0), radius * radius - offset * offset)));
    return QRect(diameter / 2 - halfChord, qRound(top * diameter),
                 halfChord * 2, qRound(bottom * diameter) - qRound(top * diameter));
}

namespace {
class ArcLabel : public QLabel
{
public:
    ArcLabel(bool bottom, QWidget* parent) : QLabel(parent), bottom(bottom)
    {
        setTextFormat(Qt::PlainText);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const QPointF center(parentWidget()->width() / 2. - x(),
                             parentWidget()->height() / 2. - y());
        const qreal edgeRadius = parentWidget()->width() * 263.0 / DESIGN - 20;
        const QFontMetricsF metrics(font());
        const qreal radius = edgeRadius - metrics.height() / 2;
        if (radius <= 0)
            return;

        const qreal innerHeight = bottom ? -center.y() : center.y() - height();
        const qreal maxAngle = qAcos(qBound(qreal(0), (innerHeight + metrics.height() / 2) / radius, qreal(1)));
        const QString caption = metrics.elidedText(text(), Qt::ElideRight, 2 * radius * maxAngle);
        QTextLayout layout(caption, font());
        layout.beginLayout();
        QTextLine line = layout.createLine();
        if (line.isValid())
            line.setNumColumns(caption.size());
        layout.endLayout();
        if (!line.isValid())
            return;

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(palette().color(QPalette::WindowText));
        const qreal direction = bottom ? 1 : -1;
        const qreal baseline = (metrics.ascent() - metrics.descent()) / 2;
        for (const QGlyphRun& run : layout.glyphRuns()) {
            const auto glyphs = run.glyphIndexes();
            const auto positions = run.positions();
            const QRawFont rawFont = run.rawFont();
            const auto advances = rawFont.advancesForGlyphIndexes(glyphs);
            for (int i = 0; i < glyphs.size(); ++i) {
                const qreal halfAdvance = advances.at(i).x() / 2;
                const qreal angle = (positions.at(i).x() + halfAdvance - line.naturalTextWidth() / 2) / radius;
                painter.save();
                painter.translate(center + QPointF(radius * qSin(angle), direction * radius * qCos(angle)));
                painter.rotate(-direction * qRadiansToDegrees(angle));
                painter.translate(-halfAdvance, baseline + positions.at(i).y() - line.ascent());
                painter.drawPath(rawFont.pathForGlyph(glyphs.at(i)));
                painter.restore();
            }
        }
    }

private:
    const bool bottom;
};

class SectionRule : public QWidget
{
public:
    explicit SectionRule(QWidget* parent) : QWidget(parent)
    {
        setFixedHeight(12);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QLinearGradient tone(0, 0, width(), 0);
        tone.setColorAt(0, QColor(210, 150, 102, 0));
        tone.setColorAt(.5, QColor(210, 150, 102, 170));
        tone.setColorAt(1, QColor(210, 150, 102, 0));
        painter.setPen(QPen(tone, 1));
        QPainterPath arc;
        arc.moveTo(0, 1);
        arc.quadTo(width() / 2., 19, width(), 1);
        painter.drawPath(arc);
    }
};
}

QWidget* CoinArtwork::sectionRule(QWidget* parent)
{
    return new SectionRule(parent);
}

QWidget* CoinArtwork::sectionNavigation(QTabWidget* pages, Qt::Alignment alignment)
{
    pages->tabBar()->hide();
    pages->setDocumentMode(true);
    pages->setProperty("coinSections", true);
    auto* navigation = new QWidget(pages->parentWidget());
    auto* row = new QHBoxLayout(navigation);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);
    row->setAlignment(alignment);
    auto* group = new QButtonGroup(navigation);
    for (int index = 0; index < pages->count(); ++index) {
        auto* button = new QToolButton(navigation);
        button->setText(pages->tabText(index));
        button->setProperty("coinSection", true);
        button->setCheckable(true);
        button->setMinimumHeight(27);
        button->setFocusPolicy(Qt::StrongFocus);
        if (alignment == Qt::AlignHCenter) {
            button->setMinimumWidth(1);
            button->setToolButtonStyle(Qt::ToolButtonTextOnly);
            row->addWidget(button);
        } else {
            button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            QString visibleText = button->text();
            visibleText.remove('&');
            button->setMinimumWidth(button->fontMetrics().boundingRect(visibleText).width() + 14);
            row->addWidget(button, 1);
        }
        group->addButton(button);
        button->setChecked(index == pages->currentIndex());
        QObject::connect(button, &QToolButton::clicked, pages, [pages, index] {
            pages->setCurrentIndex(index);
        });
        QObject::connect(pages, &QTabWidget::currentChanged, button, [button, index](int current) {
            if (index == current)
                button->setChecked(true);
        });
    }
    return navigation;
}

void CoinArtwork::integrateViewport(QWidget* widget)
{
    widget->setProperty("coinSurface", true);
    if (auto* view = qobject_cast<QAbstractScrollArea*>(widget)) {
        view->setFrameShape(QFrame::NoFrame);
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->viewport()->setAutoFillBackground(false);
    }
}

void CoinArtwork::transitionPage(QWidget* widget)
{
    if (!widget->isVisible() || QSettings().value("reduceCoinMotion", false).toBool())
        return;
    auto* effect = new QGraphicsOpacityEffect(widget);
    effect->setOpacity(.78);
    widget->setGraphicsEffect(effect);
    auto* animation = new QPropertyAnimation(effect, "opacity", effect);
    animation->setDuration(125);
    animation->setEndValue(1.);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(animation, &QPropertyAnimation::finished, widget, [effect] {
        // Remove the compositor as soon as the transition finishes.
        effect->deleteLater();
    });
    animation->start();
}

void CoinArtwork::installTheme(QApplication& app)
{
    app.setStyle(QStringLiteral("Fusion"));
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#261b17"));
    palette.setColor(QPalette::WindowText, QColor("#f7e4cf"));
    palette.setColor(QPalette::Base, QColor("#201613"));
    palette.setColor(QPalette::AlternateBase, QColor("#2e211b"));
    palette.setColor(QPalette::Text, QColor("#f7e4cf"));
    palette.setColor(QPalette::Button, QColor("#493026"));
    palette.setColor(QPalette::ButtonText, QColor("#f7e4cf"));
    palette.setColor(QPalette::Highlight, QColor("#82513a"));
    palette.setColor(QPalette::HighlightedText, QColor("#fff3df"));
    palette.setColor(QPalette::Link, QColor("#ffc18c"));
    palette.setColor(QPalette::LinkVisited, QColor("#e0a879"));
    palette.setColor(QPalette::ToolTipBase, QColor("#34241d"));
    palette.setColor(QPalette::ToolTipText, QColor("#fff3df"));
    for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
        palette.setColor(QPalette::Disabled, role, QColor("#b09888"));
    app.setPalette(palette);
    QFont font = app.font();
    font.setPointSize(10);
    app.setFont(font);

    app.setStyleSheet(QStringLiteral(R"(
        QLabel[coinRole="heading"] { color: #ffdaaa; font-weight: bold; font-size: 15px; }
        QLabel[coinRole="muted"] { color: #d3ae93; }
        QLabel[coinRole="metric"] { color: #f7e4cf; font-weight: bold; }
        QLabel[coinRole="balance"] { color: #ffe0ad; font-weight: bold; font-size: 34px; }
        QFrame[coinCard="true"], QGroupBox {
            background-color: #35251e; border: 1px solid #674737; border-radius: 8px;
        }
        #coinPages QGroupBox { background: transparent; border: 0; }
        QTabWidget[coinSections="true"]::pane { border: 0; background: transparent; }
        QToolButton[coinSection="true"] {
            background: transparent; color: #e7bea0; border: 1px solid transparent;
            border-radius: 12px; padding: 3px 2px; font-size: 12px;
        }
        QToolButton[coinSection="true"]:hover { background: #483128; }
        QToolButton[coinSection="true"]:checked { background: #634131; color: #fff0d9; border-color: #ac7654; }
        QToolButton[coinSection="true"]:focus { border-color: #ffd094; }
        QAbstractScrollArea[coinSurface="true"] { background: transparent; border: 0; }
        QAbstractItemView[coinSurface="true"]::item { border-bottom: 1px solid #604233; }
        QHeaderView#coinListHeader { background: transparent; }
        QHeaderView#coinListHeader::section { background: transparent; border-color: #6b4b3a; }
        QGroupBox { margin-top: 10px; padding-top: 10px; }
        QGroupBox::title { subcontrol-origin: margin; left: 10px; color: #ffdaaa; }
        QPushButton, QToolButton {
            background: #493026; color: #f7e4cf; border: 1px solid #876047;
            border-radius: 5px; padding: 4px 8px; min-height: 16px;
        }
        QPushButton:hover, QToolButton:hover { background: #644331; }
        QPushButton:pressed, QToolButton:pressed { background: #765039; }
        QPushButton:focus, QToolButton:focus, QPushButton:default { border-color: #ffd094; }
        QPushButton:disabled, QToolButton:disabled { color: #ac9280; border-color: #604638; }
        QPushButton[coinPrimary="true"], QDialogButtonBox QPushButton:default {
            background: #d9a271; color: #251811; font-weight: bold; border-color: #f4c391;
        }
        QPushButton[coinPrimary="true"]:hover { background: #f0bb88; }
        QPushButton[coinPrimary="true"]:disabled { background: #654938; color: #dbc4af; }
        QLineEdit, QAbstractSpinBox, QComboBox, QTextEdit, QPlainTextEdit, QTextBrowser {
            background: #201613; color: #f7e4cf; border: 1px solid #79523e; border-radius: 4px;
        }
        QLineEdit, QAbstractSpinBox, QComboBox { padding: 4px 6px; min-height: 16px; }
        QAbstractSpinBox QLineEdit { border: 0; padding: 0; }
        QLineEdit:focus, QAbstractSpinBox:focus, QComboBox:focus, QTextEdit:focus { border-color: #ffcd91; }
        QCheckBox, QRadioButton { spacing: 6px; }
        QCheckBox:focus, QRadioButton:focus { color: #ffcd91; }
        QCheckBox::indicator, QRadioButton::indicator {
            width: 12px; height: 12px; background: #201613; border: 1px solid #a7795a;
        }
        QCheckBox::indicator { border-radius: 2px; }
        QRadioButton::indicator { border-radius: 7px; }
        QCheckBox::indicator:checked, QRadioButton::indicator:checked {
            background: #e7b184; border: 2px solid #6b4733; width: 10px; height: 10px;
        }
        QCheckBox::indicator:disabled, QRadioButton::indicator:disabled { border-color: #705244; }
        QCheckBox::indicator:checked:disabled, QRadioButton::indicator:checked:disabled { background: #9d7b63; }
        QAbstractItemView {
            background: #201613; alternate-background-color: #2d201a;
            border: 1px solid #674737; border-radius: 4px; gridline-color: #51382b;
            selection-background-color: #82513a; selection-color: #fff3df;
        }
        QAbstractItemView::item:hover { background: #503527; }
        QAbstractItemView::item:selected { background: #82513a; }
        QHeaderView { background: #3b2920; }
        QHeaderView::section {
            background: #3b2920; color: #f5cba6; padding: 4px;
            border: 0; border-bottom: 1px solid #79523e;
        }
        QTableCornerButton::section { background: #3b2920; border: 0; }
        QTabWidget::pane { border: 1px solid #674737; border-radius: 5px; }
        QTabBar::tab {
            background: #3b2920; color: #e8c5ab; border: 1px solid #674737;
            padding: 5px 7px; border-top-left-radius: 5px; border-top-right-radius: 5px;
        }
        QTabBar::tab:selected { background: #765039; color: #fff3df; border-color: #ae7c55; }
        QTabBar::tab:hover, QTabBar::tab:focus { color: #fff3df; border-color: #e0ac78; }
        QScrollBar { background: transparent; border: 0; margin: 0; }
        QScrollBar:vertical { width: 0; }
        QScrollBar:horizontal { height: 0; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; border: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
        QProgressBar {
            background: #201613; color: #fff1db; border: 1px solid #79523e;
            border-radius: 4px; text-align: center;
        }
        QProgressBar::chunk { background: #9c694a; border-radius: 3px; }
        QMenu, QToolTip { background: #35251e; color: #ffe6cf; border: 1px solid #a77655; }
        QMenu::item { padding: 5px 20px; }
        QMenu::item:selected { background: #765039; }
        QMenu::item:disabled { color: #ae9584; }
        QMenu::separator { height: 1px; background: #674737; margin: 4px 8px; }
    )"));
}

namespace {
class CoinDialogWindow : public QDialog
{
public:
    explicit CoinDialogWindow(QWidget* parent)
        : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint)
    {
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        CoinArtwork::paintFace(painter, rect());
    }
};

int execStandalone(QDialog& dialog, bool scrollContent)
{
    QWidget* parent = dialog.parentWidget();
    const QScreen* screen = parent && parent->window()->windowHandle()
        ? parent->window()->windowHandle()->screen() : QGuiApplication::primaryScreen();
    if (!screen)
        return dialog.exec();

    CoinDialogWindow shell(parent);
    shell.setWindowTitle(dialog.windowTitle());
    shell.setWindowIcon(QIcon(QStringLiteral(":/icons/jotcoin")));
    const int diameter = qMin(720, CoinArtwork::screenDiameter(*screen));
    CoinArtwork::configureWindow(shell, diameter);
    shell.move(screen->availableGeometry().center() - shell.rect().center());

    auto* title = new QLabel(dialog.windowTitle(), &shell);
    title->setTextFormat(Qt::PlainText);
    title->setWordWrap(true);
    title->setAlignment(Qt::AlignCenter);
    title->setGeometry(diameter / 5, diameter * 16 / 100, diameter * 3 / 5, diameter / 10);
    title->setStyleSheet("color: #ffe5c5; background: transparent; font-weight: bold;");

    const auto flags = dialog.windowFlags();
    const bool deleteOnClose = dialog.testAttribute(Qt::WA_DeleteOnClose);
    dialog.setAttribute(Qt::WA_DeleteOnClose, false);

    QScrollArea* scroll = nullptr;
    if (scrollContent) {
        scroll = new QScrollArea(&shell);
        scroll->setGeometry(CoinArtwork::safeBand(diameter, .27, .73));
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        dialog.setWindowFlags(Qt::Widget);
        scroll->setWidget(&dialog);
    } else {
        dialog.setParent(&shell, Qt::Widget);
        dialog.setGeometry(diameter * 16 / 100, diameter * 25 / 100,
                           diameter * 68 / 100, diameter * 50 / 100);
    }
    QObject::connect(&dialog, &QDialog::finished, &shell, &QDialog::done);
    dialog.show();
    const int result = shell.exec();
    if (dialog.isVisibleTo(&shell))
        dialog.reject();
    if (scroll)
        scroll->takeWidget();
    dialog.setParent(parent, flags);
    if (deleteOnClose)
        dialog.deleteLater();
    return result;
}
}

bool CoinArtwork::startSystemMove(QWidget& widget)
{
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    if (QWindow* handle = widget.windowHandle())
        return handle->startSystemMove();
#else
    Q_UNUSED(widget);
#endif
    return false;
}

CoinFace::CoinFace(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_NoSystemBackground);
    setObjectName("coinFace");
    setStyleSheet(
        "#coinTitle, #coinStatus { color: #efd6b9; background: transparent; }"
        "QToolButton[coinControl=true] { color: #ffe5c5; background: transparent;"
        " border: 1px solid transparent; border-radius: 12px; padding: 2px; }"
        "QToolButton[coinControl=true]:hover { background: #61402e; }"
        "QToolButton[coinControl=true]:focus { border-color: #ffcf91; }"
        "QToolButton[coinControl=true]:disabled { color: #ae9482; }"
        "QToolButton[coinControl=true]::menu-indicator { image: none; }"
        "#coinNavigation QToolButton { background: #4c3025;"
        " border: 1px solid #986744; border-radius: 7px; padding: 2px 6px; }"
        "#coinNavigation QToolButton:hover:enabled { background: #68432e; }"
        "#coinNavigation QToolButton[coinActive=true],"
        " #coinNavigation[walletSection=true] QToolButton:checked {"
        " color: #fff2dc; background: #824d2d; border-color: #e6ad72; }"
        "#coinNavigation QToolButton:focus { border: 2px solid #ffe1a6; padding: 1px 5px; }");
    walletContent = new QWidget(this);
    title = new ArcLabel(false, walletContent);
    title->setText(tr("JOTCOIN CORE"));
    title->setObjectName("coinTitle");
    title->setAlignment(Qt::AlignCenter);
    status = new ArcLabel(true, walletContent);
    status->setObjectName("coinStatus");
    status->setAlignment(Qt::AlignCenter);
    setNetwork(tr("Starting node"));
    progressBar = new QProgressBar(walletContent);
    progressBar->setStyleSheet("QProgressBar { color: #ffe5c5; border: 1px solid #89634b;"
        " background: #39251f; text-align: center; } QProgressBar::chunk { background: #86533a; }");
    progressBar->hide();

    pages = new QStackedWidget(walletContent);
    pages->setObjectName("coinPages");

    notification = new QFrame(walletContent);
    notification->setProperty("coinCard", true);
    notification->setObjectName("coinNotification");
    notification->setCursor(Qt::ArrowCursor);
    auto* noticeLayout = new QVBoxLayout(notification);
    noticeLayout->setContentsMargins(6, 4, 6, 4);
    noticeLayout->setSpacing(2);
    auto* noticeHeader = new QHBoxLayout;
    notificationTitle = new QLabel(notification);
    notificationTitle->setProperty("coinRole", "heading");
    notificationTitle->setTextFormat(Qt::PlainText);
    notificationTitle->setWordWrap(true);
    noticeHeader->addWidget(notificationTitle, 1);
    auto* dismissNotice = new QToolButton(notification);
    dismissNotice->setText(QString::fromUtf8("×"));
    dismissNotice->setFixedSize(25, 22);
    dismissNotice->setAccessibleName(tr("Dismiss notification"));
    connect(dismissNotice, &QToolButton::clicked, this, &CoinFace::dismissNotification);
    noticeHeader->addWidget(dismissNotice);
    noticeLayout->addLayout(noticeHeader);
    notificationBody = new QTextBrowser(notification);
    notificationBody->setOpenLinks(false);
    notificationBody->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    notificationBody->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    notificationBody->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    notificationBody->document()->setDocumentMargin(2);
    notificationBody->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    noticeLayout->addWidget(notificationBody, 1);
    notification->hide();
    notificationTimer.setSingleShot(true);
    connect(&notificationTimer, &QTimer::timeout, this, &CoinFace::dismissNotification);

    navigation = new QWidget(walletContent);
    navigation->setObjectName("coinNavigation");
    for (const QString& label : {tr("Overview"), tr("Send"), tr("Receive"), tr("Transactions"), tr("Console"), tr("Settings")}) {
        auto* control = button(label, label);
        control->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        control->setParent(navigation);
        navButtons.append(control);
    }
    menuButton = button(tr("Menu"), tr("Wallet and application menu"));
    minimize = button(QString::fromUtf8("−"), tr("Minimize"));
    closeButton = button(QString::fromUtf8("×"), tr("Close"));
    setTabOrder(minimize, menuButton);
    setTabOrder(menuButton, closeButton);
    setTabOrder(closeButton, navButtons.first());
    for (int i = 1; i < navButtons.size(); ++i)
        setTabOrder(navButtons.at(i - 1), navButtons.at(i));
    connect(minimize, &QToolButton::clicked, parent, &QWidget::showMinimized);
    connect(closeButton, &QToolButton::clicked, parent, &QWidget::close);
    privacyLogo = new QToolButton(this);
    privacyLogo->setStyleSheet("QToolButton { background: transparent; border: 0; padding: 0; }");
    privacyLogo->setAccessibleName(tr("Restore wallet overview"));
    privacyLogo->setCursor(Qt::PointingHandCursor);
    privacyLogo->setFocusPolicy(Qt::StrongFocus);
    privacyLogo->hide();
    connect(privacyLogo, &QToolButton::clicked, this, &CoinFace::restoreBalance);

    privacyEscape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    privacyMinimize = new QShortcut(QKeySequence(QStringLiteral("Ctrl+M")), this);
    privacyClose = new QShortcut(QKeySequence(QKeySequence::Close), this);
    connect(privacyEscape, &QShortcut::activated, this, &CoinFace::restoreBalance);
    connect(privacyMinimize, &QShortcut::activated, parent, &QWidget::showMinimized);
    connect(privacyClose, &QShortcut::activated, parent, &QWidget::close);
    for (auto* shortcut : {privacyEscape, privacyMinimize, privacyClose})
        shortcut->setEnabled(false);

    reducedMotion = QSettings().value("reduceCoinMotion", false).toBool();
    setCursor(Qt::OpenHandCursor);
    timer.setInterval(33);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, [this] {
        angle = std::fmod(angle + clock.restart() * 0.003, 360.);
        update(rimRepaint);
    });
}

QToolButton* CoinFace::button(const QString& text, const QString& accessibleName)
{
    auto* control = new QToolButton(walletContent);
    control->setProperty("coinControl", true);
    control->setText(text);
    control->setAccessibleName(accessibleName);
    control->setToolTip(accessibleName);
    control->setCursor(Qt::PointingHandCursor);
    control->setFocusPolicy(Qt::StrongFocus);
    return control;
}

void CoinFace::setActions(const QList<QAction*>& actions, QMenu* menu, bool walletEnabled)
{
    for (int i = 0; i < actions.size(); ++i) {
        QToolButton* control = navButtons.at(i);
        const QString label = control->text();
        control->setDefaultAction(actions.at(i));
        const auto refresh = [control, label] { control->setText(label); };
        connect(actions.at(i), &QAction::changed, control, refresh);
        refresh();
        control->setToolButtonStyle(Qt::ToolButtonTextOnly);
        control->setVisible(walletEnabled || i >= 4);
    }
    const auto refreshSection = [this, walletEnabled](int index) {
        QWidget* current = index >= 0 ? pages->widget(index) : nullptr;
        navigation->setProperty("walletSection", walletEnabled && index == 0);
        for (int i = 0; i < navButtons.size(); ++i) {
            auto* control = navButtons.at(i);
            control->setProperty("coinActive", (i == 4 && index == (walletEnabled ? 1 : 0)) ||
                (i == 5 && current && current->property("coinSettings").toBool()));
            control->style()->unpolish(control);
            control->style()->polish(control);
            control->update();
        }
    };
    connect(pages, &QStackedWidget::currentChanged, this, refreshSection);
    refreshSection(pages->currentIndex());
    menuButton->setMenu(menu);
    menuButton->setPopupMode(QToolButton::InstantPopup);
}

QWidget* CoinFace::addPage(QWidget* widget, bool scroll)
{
    QWidget* page = scroll ? static_cast<QWidget*>(CoinArtwork::scrollPage(widget)) : widget;
    pages->addWidget(page);
    return page;
}

bool CoinFace::showPage(QWidget* page)
{
    if (modalDepth)
        return false;
    dismissDialog();
    if (pages->currentWidget() != page) {
        pages->setCurrentWidget(page);
        if (qobject_cast<QScrollArea*>(page))
            CoinArtwork::transitionPage(page);
    }
    return true;
}

void CoinFace::hideBalance()
{
    if (balanceHidden || modalDepth || openPage)
        return;
    if (privacyArtwork.isNull()) {
        privacyArtwork.load(QStringLiteral(":/icons/jotcoin-face"));
        privacyArtworkBounds = visibleArtworkBounds(privacyArtwork);
    }
    balanceHidden = true;
    dismissNotification();
    walletContent->hide();
    privacyLogo->show();
    privacyLogo->setFocus(Qt::OtherFocusReason);
    update(privacyLogo->geometry());
    for (auto* shortcut : {privacyEscape, privacyMinimize, privacyClose})
        shortcut->setEnabled(true);
}

void CoinFace::restoreBalance()
{
    if (!balanceHidden)
        return;
    balanceHidden = false;
    privacyLogo->hide();
    update(privacyLogo->geometry());
    walletContent->show();
    for (auto* shortcut : {privacyEscape, privacyMinimize, privacyClose})
        shortcut->setEnabled(false);
    restoreOverview();
}

void CoinFace::restoreOverview()
{
    overviewPending = modalDepth != 0;
    if (!overviewPending) {
        navButtons.first()->click();
        navButtons.first()->setFocus(Qt::OtherFocusReason);
    }
}

void CoinFace::reveal()
{
    if (!window()->isVisible() || window()->isMinimized()) {
        window()->showNormal();
        window()->raise();
        window()->activateWindow();
    }
}

void CoinFace::dismissDialog()
{
    if (openPage)
        openPage->reject();
}

CoinFace* CoinFace::forWidget(QWidget* widget)
{
    if (widget) {
        QMainWindow* window = qobject_cast<QMainWindow*>(widget->window());
        if (window)
            return dynamic_cast<CoinFace*>(window->centralWidget());
    }
    return nullptr;
}

QScrollArea* CoinFace::addDialog(QDialog& dialog)
{
    dismissNotification();
    dialog.setWindowFlags(Qt::Widget);
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    auto* heading = new QLabel(dialog.windowTitle(), page);
    heading->setTextFormat(Qt::PlainText);
    heading->setWordWrap(true);
    heading->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    QFont font = heading->font();
    font.setBold(true);
    heading->setFont(font);
    heading->setProperty("coinRole", "heading");
    heading->setAlignment(Qt::AlignHCenter);
    layout->setContentsMargins(4, 8, 4, 0);
    layout->setSpacing(6);
    if (!qobject_cast<QFileDialog*>(&dialog)) {
        for (auto* text : dialog.findChildren<QTextEdit*>()) {
            if (text->isReadOnly())
                CoinArtwork::integrateViewport(text);
        }
        for (auto* table : dialog.findChildren<QTableView*>()) {
            CoinArtwork::integrateViewport(table);
            table->setAlternatingRowColors(false);
            table->setShowGrid(false);
            table->horizontalHeader()->setObjectName("coinListHeader");
        }
    }
    if (!heading->text().isEmpty())
        layout->addWidget(heading);
    if (qobject_cast<QMessageBox*>(&dialog) || dialog.sizePolicy().verticalPolicy() == QSizePolicy::Maximum) {
        layout->addWidget(&dialog);
        layout->addStretch();
    } else {
        layout->addWidget(&dialog, 1);
    }
    auto* scroll = static_cast<QScrollArea*>(addPage(page));
    const bool settings = dialog.property("coinSettings").toBool();
    scroll->setProperty("coinSettings", settings);
    pages->setCurrentWidget(scroll);
    dialog.show();
    return scroll;
}

int CoinFace::execDialog(QDialog& dialog, bool scrollStandalone)
{
    auto* face = forWidget(dialog.parentWidget());
    if (!face)
        return execStandalone(dialog, scrollStandalone);

    face->reveal();

    // Nested prompts return to the exact page and preserve the caller's result handling.
    QWidget* parent = dialog.parentWidget();
    const auto flags = dialog.windowFlags();
    const bool deleteOnClose = dialog.testAttribute(Qt::WA_DeleteOnClose);
    dialog.setAttribute(Qt::WA_DeleteOnClose, false);
    QPointer<QWidget> previous = face->pages->currentWidget();
    QPointer<QWidget> focus = QApplication::focusWidget();
    QEventLoop loop;
    connect(&dialog, &QDialog::finished, &loop, &QEventLoop::quit);
    ++face->modalDepth;
    face->navigation->setEnabled(false);
    face->menuButton->setEnabled(false);
    auto* scroll = face->addDialog(dialog);
    loop.exec(QEventLoop::DialogExec);
    const int result = dialog.result();
    dialog.hide();
    dialog.setParent(parent, flags);
    delete scroll;
    if (previous)
        face->pages->setCurrentWidget(previous);
    if (--face->modalDepth == 0) {
        face->navigation->setEnabled(true);
        face->menuButton->setEnabled(true);
    }
    if (focus)
        focus->setFocus();
    if (face->overviewPending && face->modalDepth == 0)
        face->restoreOverview();
    if (deleteOnClose)
        dialog.deleteLater();
    return result;
}

void CoinFace::openDialog(QDialog* dialog)
{
    auto* face = forWidget(dialog->parentWidget());
    if (!face) {
        execStandalone(*dialog, true);
        return;
    }
    if (face->modalDepth) {
        if (dialog->testAttribute(Qt::WA_DeleteOnClose))
            dialog->deleteLater();
        return;
    }

    face->reveal();
    face->dismissDialog();
    QPointer<QWidget> previous = face->pages->currentWidget();
    QPointer<QWidget> owner = dialog->parentWidget();
    const auto flags = dialog->windowFlags();
    const bool deleteOnClose = dialog->testAttribute(Qt::WA_DeleteOnClose);
    dialog->setAttribute(Qt::WA_DeleteOnClose, false);
    face->openPage = dialog;
    auto* scroll = face->addDialog(*dialog);
    connect(dialog, &QDialog::finished, scroll, [=] {
        disconnect(dialog, nullptr, scroll, nullptr);
        face->openPage = nullptr;
        dialog->setParent(owner, flags);
        face->pages->removeWidget(scroll);
        scroll->deleteLater();
        if (previous)
            face->pages->setCurrentWidget(previous);
        if (deleteOnClose)
            dialog->deleteLater();
    });
}

namespace {
QMessageBox::StandardButton coinMessage(QWidget* parent, QMessageBox::Icon icon,
    const QString& title, const QString& text, QMessageBox::StandardButtons buttons,
    QMessageBox::StandardButton defaultButton)
{
    QMessageBox box(icon, title, text, buttons, parent);
    box.setDefaultButton(defaultButton);
    CoinFace::execDialog(box);
    return box.standardButton(box.clickedButton());
}
}

#define COIN_MESSAGE(method, icon) \
QMessageBox::StandardButton CoinFace::method(QWidget* parent, const QString& title, \
    const QString& text, QMessageBox::StandardButtons buttons, QMessageBox::StandardButton defaultButton) \
{ \
    return coinMessage(parent, QMessageBox::icon, title, text, buttons, defaultButton); \
}

COIN_MESSAGE(question, Question)
COIN_MESSAGE(warning, Warning)
COIN_MESSAGE(critical, Critical)
COIN_MESSAGE(information, Information)
#undef COIN_MESSAGE

void CoinFace::setNetworkName(const QString& name)
{
    if (!name.isEmpty())
        title->setText(tr("JOTCOIN CORE %1").arg(name.toUpper()));
}

void CoinFace::setNetwork(const QString& text) { networkStatus = text; updateStatus(); }
void CoinFace::setSync(const QString& text) { syncStatus = text; updateStatus(); }
void CoinFace::setSecurity(const QString& text) { securityStatus = text; updateStatus(); }

bool CoinFace::showNotification(const QString& heading, const QString& text)
{
    if (balanceHidden)
        return true;
    if (!isVisible() || !window()->isActiveWindow() || modalDepth || openPage)
        return false;

    notificationTitle->setText(heading);
    notificationBody->setPlainText(text);
    status->hide();
    notification->show();
    notification->raise();
    notificationTimer.start(10000);
    return true;
}

void CoinFace::dismissNotification()
{
    notificationTimer.stop();
    notification->hide();
    status->show();
}

void CoinFace::setProgress(const QString& title, int progress)
{
    progressBar->setValue(progress);
    progressBar->setFormat(title + QStringLiteral(" %p%"));
    progressBar->setVisible(progress < 100);
}

void CoinFace::updateStatus()
{
    QStringList parts{networkStatus, syncStatus, securityStatus};
    parts.removeAll(QString());
    status->setText(parts.join(QStringLiteral("   ·   ")));
}

void CoinFace::setReducedMotion(bool reduced)
{
    reducedMotion = reduced;
    QSettings().setValue("reduceCoinMotion", reduced);
    refreshAnimation();
}

void CoinFace::refreshAnimation()
{
    if (isVisible() && window()->isActiveWindow() && !window()->isMinimized() && !reducedMotion) {
        if (!timer.isActive()) {
            clock.start();
            timer.start();
        }
    } else {
        timer.stop();
    }
}

void CoinFace::showEvent(QShowEvent*) { refreshAnimation(); }
void CoinFace::hideEvent(QHideEvent*) { timer.stop(); }

void CoinFace::resizeEvent(QResizeEvent*)
{
    walletContent->setGeometry(rect());
    const int logoSide = qRound(2 * INNER_RING_RADIUS * width() / DESIGN);
    privacyLogo->setGeometry((width() - logoSide) / 2, (height() - logoSide) / 2, logoSide, logoSide);
    privacyLogo->setMask(QRegion(privacyLogo->rect(), QRegion::Ellipse));
    const qreal scale = width() / qreal(DESIGN);
    const auto place = [scale](QWidget* widget, int x, int y, int w, int h, int pixels) {
        widget->setGeometry(qRound(x * scale), qRound(y * scale),
                            qRound(w * scale), qRound(h * scale));
        QFont font = widget->font();
        font.setPixelSize(qBound(12, qRound(pixels * scale), 24));
        widget->setFont(font);
    };
    place(title, 0, 0, DESIGN, 130, 17);
    place(minimize, 242, 119, 32, 20, 19);
    place(menuButton, 281, 119, 78, 20, 13);
    place(closeButton, 366, 119, 32, 20, 19);

    const int diameter = width();
    const int gap = qMax(4, qRound(7 * scale));
    const int buttonHeight = qMax(24, qRound(29 * scale));
    QFont navFont = QApplication::font();
    navFont.setPixelSize(qBound(10, qRound(13 * scale), 17));
    int visibleCount = 0;
    int buttonWidth = qRound(104 * scale);
    for (QToolButton* control : navButtons) {
        if (control->isHidden())
            continue;
        ++visibleCount;
        control->setFont(navFont);
        buttonWidth = qMax(buttonWidth, control->sizeHint().width());
    }
    const int columns = qMin(3, qMax(1, visibleCount));
    const int rows = (visibleCount + columns - 1) / columns;
    const int navHeight = rows * buttonHeight + qMax(0, rows - 1) * gap;
    const int navTop = qRound(166 * scale);
    const int availableWidth = CoinArtwork::safeBand(diameter, navTop / qreal(diameter),
        (navTop + navHeight) / qreal(diameter)).width();
    buttonWidth = qMin(buttonWidth, (availableWidth - (columns - 1) * gap) / columns);
    const int navWidth = columns * buttonWidth + (columns - 1) * gap;
    navigation->setGeometry((diameter - navWidth) / 2, navTop, navWidth, navHeight);
    int slot = 0;
    for (QToolButton* control : navButtons) {
        if (control->isHidden())
            continue;
        control->setGeometry((slot % columns) * (buttonWidth + gap),
                             (slot / columns) * (buttonHeight + gap),
                             buttonWidth, buttonHeight);
        ++slot;
    }
    const qreal contentTop = (navTop + navHeight + gap) / qreal(diameter);
    const QRect content = CoinArtwork::safeBand(diameter, contentTop, .754);
    pages->setGeometry(content);
    place(status, 0, 490, DESIGN, DESIGN - 490, 9);
    place(notification, 184, 434, 272, 49, 12);
    place(progressBar, 235, 523, 170, 17, 11);
    notification->raise();
    QFont contentFont = QApplication::font();
    contentFont.setPixelSize(qBound(12, qRound(14 * scale), 14));
    pages->setFont(contentFont);
    const int inset = width() * 54 / DESIGN;
    rimRepaint = QRegion(rect(), QRegion::Ellipse).subtracted(
        QRegion(rect().adjusted(inset, inset, -inset, -inset), QRegion::Ellipse));
    body = QPixmap();
}

void CoinFace::buildArtwork()
{
    const qreal dpr = devicePixelRatioF();
    const QSize pixels = (size() * dpr);
    const auto surface = [pixels, dpr] {
        QPixmap pixmap(pixels);
        pixmap.setDevicePixelRatio(dpr);
        pixmap.fill(Qt::transparent);
        return pixmap;
    };
    body = surface();
    rim = surface();
    const auto center = [this](QPainter& painter) {
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(width() / 2., height() / 2.);
        painter.scale(width() / qreal(DESIGN), width() / qreal(DESIGN));
        painter.setPen(Qt::NoPen);
    };
    {
        QPainter painter(&body);
        CoinArtwork::paintFace(painter, rect());
    }
    {
        QPainter painter(&rim);
        center(painter);
        painter.setPen(QPen(QColor(96, 51, 34, 140), 1));
        for (int i = 0; i < 180; ++i) {
            painter.drawLine(QPointF(0, -316), QPointF(0, -311));
            painter.rotate(2);
        }
        QFont engraving = QApplication::font();
        engraving.setStyleHint(QFont::Serif);
        engraving.setPixelSize(20);
        engraving.setWeight(QFont::DemiBold);
        const QString inscriptions[] = {
            QStringLiteral("EVERY ι COUNTS"),
            QStringLiteral("QUANTUM RESISTANT"),
            QStringLiteral("DIGITAL BRONZE")
        };
        constexpr int inscriptionCount = sizeof(inscriptions) / sizeof(inscriptions[0]);
        constexpr int segmentCount = 2 * inscriptionCount;
        constexpr qreal segmentAngle = 360.0 / segmentCount;
        const qreal radius = 286;
        const qreal availableArc = radius * qDegreesToRadians(segmentAngle) - 24;
        qreal inscriptionWidths[segmentCount] = {};
        for (int segment = 0; segment < segmentCount; ++segment) {
            const QString& inscription = inscriptions[segment % inscriptionCount];
            auto font = engraving;
            const auto measure = [&inscription](const QFontMetricsF& metrics) {
                qreal width = 0;
                for (QChar glyph : inscription)
                    width += advance(metrics, glyph);
                return width;
            };
            QFontMetricsF metrics(font);
            qreal glyphLength = measure(metrics);
            while (glyphLength > availableArc && font.pixelSize() > 1) {
                font.setPixelSize(font.pixelSize() - 1);
                metrics = QFontMetricsF(font);
                glyphLength = measure(metrics);
            }
            painter.setFont(font);
            const int gaps = inscription.size() - 1;
            const qreal tracking = qBound(qreal(0), (availableArc - glyphLength) / gaps, qreal(3));
            inscriptionWidths[segment] = glyphLength + gaps * tracking;
            qreal position = -inscriptionWidths[segment] / 2;
            for (QChar glyph : inscription) {
                const qreal glyphWidth = advance(metrics, glyph);
                painter.save();
                painter.rotate(segment * segmentAngle + qRadiansToDegrees((position + glyphWidth / 2) / radius));
                painter.setPen(QColor("#362218"));
                painter.drawText(QPointF(-glyphWidth / 2, -radius + 5), QString(glyph));
                painter.setPen(Qt::white);
                painter.drawText(QPointF(-glyphWidth / 2, -radius + 4), QString(glyph));
                painter.restore();
                position += glyphWidth + tracking;
            }
        }
        const qreal diamondRadius = radius - 4 - QFontMetricsF(engraving).boundingRect(QStringLiteral("H")).center().y();
        for (int segment = 0; segment < segmentCount; ++segment) {
            const qreal gapOffset = (inscriptionWidths[segment] - inscriptionWidths[(segment + 1) % segmentCount]) / 4;
            painter.save();
            painter.rotate(segment * segmentAngle + segmentAngle / 2 + qRadiansToDegrees(gapOffset / radius));
            painter.setPen(Qt::NoPen);
            painter.setBrush(Qt::white);
            painter.translate(0, -diamondRadius);
            painter.rotate(45);
            painter.drawRect(QRectF(-2.5, -2.5, 5, 5));
            painter.restore();
        }
    }
}

void CoinFace::paintEvent(QPaintEvent*)
{
    if (body.isNull() || body.devicePixelRatio() != devicePixelRatioF())
        buildArtwork();
    QPainter painter(this);
    painter.drawPixmap(0, 0, body);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const QPointF center(width() / 2., height() / 2.);
    if (balanceHidden && !privacyArtworkBounds.isEmpty()) {
        const QRectF sourceBounds(privacyArtworkBounds);
        const qreal innerDiameter = 2 * INNER_RING_RADIUS * width() / DESIGN;
        // Tuck the outer edge of the photographed bevel under the ring,
        // leaving its bronze surface visible inside the circular opening.
        const qreal bevelAllowance = 28 * width() / qreal(DESIGN);
        const qreal scale = (innerDiameter + 2 * bevelAllowance)
            / qMax(sourceBounds.width(), sourceBounds.height());
        QPainterPath opening;
        opening.addEllipse(center, innerDiameter / 2, innerDiameter / 2);
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setClipPath(opening, Qt::IntersectClip);
        const QRectF target(center - scale * sourceBounds.center(),
                            QSizeF(privacyArtwork.size()) * scale);
        painter.drawPixmap(target, privacyArtwork, QRectF(privacyArtwork.rect()));
        painter.restore();
    }
    painter.translate(center);
    painter.rotate(angle);
    painter.drawPixmap(QPointF(-width() / 2., -height() / 2.), rim);
}

void CoinFace::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
        return;
    dragging = false;
    const QPointF center(width() / 2., height() / 2.);
    if (QLineF(event->localPos(), center).length() > width() / 2.)
        return;
    if (CoinArtwork::startSystemMove(*window()))
        return;
    dragging = true;
    dragOffset = event->globalPos() - window()->frameGeometry().topLeft();
}

void CoinFace::mouseMoveEvent(QMouseEvent* event)
{
    if (dragging && event->buttons().testFlag(Qt::LeftButton))
        window()->move(event->globalPos() - dragOffset);
}

