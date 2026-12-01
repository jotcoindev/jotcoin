// Copyright (c) 2011-2016 The Bitcoin Core developers
// Copyright (c) 2020-2022 The Soqucoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#if defined(HAVE_CONFIG_H)
#include "config/bitcoin-config.h"
#endif

#include "splashscreen.h"

#include "coinface.h"
#include "networkstyle.h"

#include "clientversion.h"
#include "init.h"
#include "ui_interface.h"

#ifdef ENABLE_WALLET
#include "wallet/wallet.h"
#endif

#include <QApplication>
#include <QCloseEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QTextEdit>
#include <QTextOption>

#include <boost/bind/bind.hpp>

namespace {
QFont SplashFont(int pixels, bool title = false)
{
    QFont font = QApplication::font();
    font.setPixelSize(pixels);
    if (title)
        font.setWeight(QFont::DemiBold);
    return font;
}
}

SplashScreen::SplashScreen(const NetworkStyle *networkStyle) :
    QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint),
    status(new QTextEdit(this)),
    networkName(networkStyle->getTitleAddText())
{
    setWindowTitle(QString::fromStdString(FormatProductVersion()));
    setWindowIcon(networkStyle->getAppIcon());

    const QRect area = QGuiApplication::primaryScreen()->availableGeometry();
    const int diameter = qMin(560, qMin(area.width(), area.height()) * 9 / 10);
    CoinArtwork::configureWindow(*this, diameter);
    move(area.center() - rect().center());

    status->setObjectName("startupStatus");
    status->setAccessibleName(tr("Core startup messages"));
    status->setReadOnly(true);
    status->setFrameShape(QFrame::NoFrame);
    status->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    status->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    status->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    status->setFont(SplashFont(qBound(12, diameter / 32, 17)));
    status->setStyleSheet("QTextEdit { color: #efd6b9; background: transparent; border: none; }");
    status->viewport()->setAutoFillBackground(false);
    status->setGeometry(CoinArtwork::safeBand(diameter, .55, .77));
    status->hide();

    subscribeToCoreSignals();
}

SplashScreen::~SplashScreen()
{
    unsubscribeFromCoreSignals();
}

void SplashScreen::slotFinish(QWidget *mainWin)
{
    Q_UNUSED(mainWin);

    /* If the window is minimized, hide() will be ignored. */
    /* Make sure we de-minimize the splashscreen window before hiding */
    if (isMinimized())
        showNormal();
    hide();
    deleteLater(); // No more need for this
}

static void InitMessage(SplashScreen *splash, const std::string &message)
{
    QMetaObject::invokeMethod(splash, "showMessage",
        Qt::QueuedConnection,
        Q_ARG(QString, QString::fromStdString(message)));
}

static void ShowProgress(SplashScreen *splash, const std::string &title, int nProgress)
{
    QMetaObject::invokeMethod(splash, "showProgress",
        Qt::QueuedConnection,
        Q_ARG(QString, QString::fromStdString(title)),
        Q_ARG(int, nProgress));
}

#ifdef ENABLE_WALLET
void SplashScreen::ConnectWallet(CWallet* wallet)
{
    walletProgressConnections.emplace_back(wallet->ShowProgress.connect(
        boost::bind(ShowProgress, this, boost::placeholders::_1, boost::placeholders::_2)));
}
#endif

void SplashScreen::subscribeToCoreSignals()
{
    // Connect signals to client
    uiInterface.InitMessage.connect(boost::bind(InitMessage, this,
                                                boost::placeholders::_1));
    uiInterface.ShowProgress.connect(boost::bind(ShowProgress, this,
                                                 boost::placeholders::_1,boost::placeholders::_2));
#ifdef ENABLE_WALLET
    uiInterface.LoadWallet.connect(boost::bind(&SplashScreen::ConnectWallet, this,
                                               boost::placeholders::_1));
#endif
}

void SplashScreen::unsubscribeFromCoreSignals()
{
    // Disconnect signals from client
    uiInterface.InitMessage.disconnect(boost::bind(InitMessage, this,
                                                   boost::placeholders::_1));
    uiInterface.ShowProgress.disconnect(boost::bind(ShowProgress, this,
                                                    boost::placeholders::_1,
                                                    boost::placeholders::_2));
#ifdef ENABLE_WALLET
    uiInterface.LoadWallet.disconnect(boost::bind(&SplashScreen::ConnectWallet, this,
                                                  boost::placeholders::_1));
#endif
    walletProgressConnections.clear();
}

void SplashScreen::showMessage(const QString &message)
{
    QTextCursor cursor = status->textCursor();
    cursor.movePosition(QTextCursor::End);
    if (!status->document()->isEmpty())
        cursor.insertBlock();
    QTextBlockFormat format;
    format.setAlignment(Qt::AlignHCenter);
    format.setBottomMargin(4);
    cursor.setBlockFormat(format);
    cursor.insertText(message);
    status->setTextCursor(cursor);
    status->show();
    status->ensureCursorVisible();
}

void SplashScreen::showProgress(const QString &title, int percent)
{
    // Core uses an empty title to finish an active progress notification.
    if (!title.isEmpty())
        progressTitle = title;
    if (!progressTitle.isEmpty())
        showMessage(tr("%1 %2%").arg(progressTitle).arg(percent));
    if (percent == 100)
        progressTitle.clear();
}

void SplashScreen::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    CoinArtwork::paintFace(painter, rect());

    const int logoSize = width() * 25 / 100;
    const QRect logo((width() - logoSize) / 2, width() * 13 / 100, logoSize, logoSize);
    QIcon(QStringLiteral(":/icons/jotcoin")).paint(&painter, logo);

    painter.setPen(QColor("#ffe5c5"));
    painter.setFont(SplashFont(qBound(11, width() / 21, 27), true));
    const QRect title(width() / 8, width() * 39 / 100, width() * 3 / 4, width() * 7 / 100);
    painter.drawText(title, Qt::AlignCenter, windowTitle());

    painter.setFont(SplashFont(qBound(9, width() / 39, 14)));
    painter.setPen(QColor("#efd6b9"));
    const QRect details(width() / 8, width() * 46 / 100, width() * 3 / 4, width() * 8 / 100);
    painter.drawText(details, Qt::AlignCenter, networkName.trimmed());
}

void SplashScreen::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
        return;
    dragging = !CoinArtwork::startSystemMove(*this);
    dragOffset = event->globalPos() - frameGeometry().topLeft();
}

void SplashScreen::mouseMoveEvent(QMouseEvent* event)
{
    if (dragging && event->buttons().testFlag(Qt::LeftButton))
        move(event->globalPos() - dragOffset);
}

void SplashScreen::closeEvent(QCloseEvent *event)
{
    StartShutdown(); // allows an "emergency" shutdown during startup
    event->ignore();
}
