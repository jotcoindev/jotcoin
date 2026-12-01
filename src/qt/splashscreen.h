// Copyright (c) 2011-2016 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_SPLASHSCREEN_H
#define BITCOIN_QT_SPLASHSCREEN_H

#include <QWidget>

#include <boost/signals2/connection.hpp>
#include <list>

class CWallet;
class NetworkStyle;
class QTextEdit;

/** Movable startup window that receives Core and wallet status notifications. */
class SplashScreen : public QWidget
{
    Q_OBJECT

public:
    explicit SplashScreen(const NetworkStyle *networkStyle);
    ~SplashScreen();

protected:
    void paintEvent(QPaintEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;

public Q_SLOTS:
    /** Close the splash when initialization returns. */
    void slotFinish(QWidget *mainWin);

    /** Show message and progress */
    void showMessage(const QString &message);
    void showProgress(const QString &title, int percent);

private:
    /** Connect core signals to splash screen */
    void subscribeToCoreSignals();
    /** Disconnect core signals to splash screen */
    void unsubscribeFromCoreSignals();
    /** Connect wallet signals to splash screen */
    void ConnectWallet(CWallet*);

    QTextEdit* status;
    QString networkName;
    QString progressTitle;
    QPoint dragOffset;
    bool dragging = false;

    std::list<boost::signals2::scoped_connection> walletProgressConnections;
};

#endif // BITCOIN_QT_SPLASHSCREEN_H
