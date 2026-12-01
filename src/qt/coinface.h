// Distributed under the MIT software license, see the accompanying file COPYING.
#ifndef JOTCOIN_QT_COINFACE_H
#define JOTCOIN_QT_COINFACE_H

#include <QElapsedTimer>
#include <QPixmap>
#include <QMessageBox>
#include <QRegion>
#include <QTimer>
#include <QWidget>

class QApplication;
class QFrame;
class QLabel;
class QMenu;
class QPainter;
class QToolButton;
class QStackedWidget;
class QScrollArea;
class QShortcut;
class QScreen;
class QProgressBar;
class QTextBrowser;
class QDialog;
class QTabWidget;

namespace CoinArtwork {
constexpr int DIAMETER = 640;
void paintBackground(QPainter& painter);
void paintFace(QPainter& painter, const QRect& bounds);
void configureWindow(QWidget& window, int diameter);
int screenDiameter(const QScreen& screen);
void installTheme(QApplication& app);
QScrollArea* scrollPage(QWidget* widget);
QRect safeBand(int diameter, qreal top, qreal bottom);
QWidget* sectionRule(QWidget* parent);
QWidget* sectionNavigation(QTabWidget* pages, Qt::Alignment alignment = {});
void integrateViewport(QWidget* widget);
void transitionPage(QWidget* widget);
bool startSystemMove(QWidget& widget);
}

class CoinFace : public QWidget
{
public:
    explicit CoinFace(QWidget* parent);
    void setActions(const QList<QAction*>& actions, QMenu* menu, bool walletEnabled);
    QWidget* addPage(QWidget* widget, bool scroll = true);
    bool showPage(QWidget* page);
    void dismissDialog();
    static CoinFace* forWidget(QWidget* widget);
    static int execDialog(QDialog& dialog, bool scrollStandalone = true);
    static void openDialog(QDialog* dialog);
    static QMessageBox::StandardButton question(QWidget*, const QString&, const QString&,
        QMessageBox::StandardButtons = QMessageBox::Yes | QMessageBox::No,
        QMessageBox::StandardButton = QMessageBox::NoButton);
    static QMessageBox::StandardButton warning(QWidget*, const QString&, const QString&,
        QMessageBox::StandardButtons = QMessageBox::Ok, QMessageBox::StandardButton = QMessageBox::NoButton);
    static QMessageBox::StandardButton critical(QWidget*, const QString&, const QString&,
        QMessageBox::StandardButtons = QMessageBox::Ok, QMessageBox::StandardButton = QMessageBox::NoButton);
    static QMessageBox::StandardButton information(QWidget*, const QString&, const QString&,
        QMessageBox::StandardButtons = QMessageBox::Ok, QMessageBox::StandardButton = QMessageBox::NoButton);
    void setNetworkName(const QString& name);
    void setNetwork(const QString& text);
    void setSync(const QString& text);
    void setSecurity(const QString& text);
    bool showNotification(const QString& title, const QString& text);
    void setProgress(const QString& title, int progress);
    void setReducedMotion(bool reduced);
    void refreshAnimation();
    void hideBalance();
    bool isBalanceHidden() const { return balanceHidden; }

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;

private:
    void buildArtwork();
    void restoreBalance();
    void restoreOverview();
    void reveal();
    QScrollArea* addDialog(QDialog& dialog);
    QToolButton* button(const QString& text, const QString& accessibleName);

    QWidget* walletContent;
    QToolButton* privacyLogo;
    QPixmap privacyArtwork;
    QRect privacyArtworkBounds;
    QShortcut* privacyEscape;
    QShortcut* privacyMinimize;
    QShortcut* privacyClose;
    bool balanceHidden = false;
    bool overviewPending = false;

    QLabel* title;
    QLabel* status;
    QProgressBar* progressBar;
    QFrame* notification;
    QLabel* notificationTitle;
    QTextBrowser* notificationBody;
    QTimer notificationTimer;
    QString networkStatus;
    QString syncStatus;
    QString securityStatus;
    void updateStatus();
    void dismissNotification();
    QWidget* navigation;
    QStackedWidget* pages;
    QDialog* openPage = nullptr;
    int modalDepth = 0;
    QList<QToolButton*> navButtons;
    QToolButton* menuButton;
    QToolButton* minimize;
    QToolButton* closeButton;
    QTimer timer;
    QElapsedTimer clock;
    QPixmap body;
    QPixmap rim;
    QRegion rimRepaint;
    QPoint dragOffset;
    qreal angle = 0;
    bool reducedMotion = false;
    bool dragging = false;
};

#endif
