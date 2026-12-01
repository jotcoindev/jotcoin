// Copyright (c) 2011-2016 The Bitcoin Core developers
// Copyright (c) 2022 The Soqucoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "overviewpage.h"
#include "coinface.h"
#include "ui_overviewpage.h"

#include "jotcoinunits.h"
#include "clientmodel.h"
#include "guiconstants.h"
#include "guiutil.h"
#include "optionsmodel.h"
#include "platformstyle.h"
#include "transactionfilterproxy.h"
#include "transactiontablemodel.h"
#include "walletmodel.h"

#include <QAbstractItemDelegate>
#include <QPainter>
#include <QPushButton>
#include <QToolButton>

#define DECORATION_SIZE 42
static constexpr int COMPACT_TRANSACTION_HEIGHT = 34;
static constexpr int RECENT_TRANSACTION_LIMIT = 2;

class TxViewDelegate : public QAbstractItemDelegate
{
    Q_OBJECT
public:
    TxViewDelegate(const PlatformStyle *_platformStyle, QObject *parent=nullptr):
        QAbstractItemDelegate(parent), unit(JotcoinUnits::JOT),
        platformStyle(_platformStyle)
    {

    }

    inline void paint(QPainter *painter, const QStyleOptionViewItem &option,
                      const QModelIndex &index ) const
    {
        painter->save();
        if (option.state & (QStyle::State_Selected | QStyle::State_MouseOver))
            painter->fillRect(option.rect, option.palette.highlight());

        QIcon icon = qvariant_cast<QIcon>(index.data(TransactionTableModel::RawDecorationRole));
        QRect mainRect = option.rect;
        QRect decorationRect(mainRect.topLeft(), QSize(rowHeight, rowHeight));
        int xspace = rowHeight + 8;
        int ypad = rowHeight == DECORATION_SIZE ? 6 : 2;
        int halfheight = (mainRect.height() - 2*ypad)/2;
        QRect amountRect(mainRect.left() + xspace, mainRect.top()+ypad, mainRect.width() - xspace, halfheight);
        QRect addressRect(mainRect.left() + xspace, mainRect.top()+ypad+halfheight, mainRect.width() - xspace, halfheight);
        icon = platformStyle->SingleColorIcon(icon);
        icon.paint(painter, decorationRect);

        QDateTime date = index.data(TransactionTableModel::DateRole).toDateTime();
        QString address = index.data(Qt::DisplayRole).toString();
        qint64 amount = index.data(TransactionTableModel::AmountRole).toLongLong();
        bool confirmed = index.data(TransactionTableModel::ConfirmedRole).toBool();
        QVariant value = index.data(Qt::ForegroundRole);
        QColor foreground = option.palette.color(QPalette::Text);
        if(value.canConvert<QBrush>())
        {
            QBrush brush = qvariant_cast<QBrush>(value);
            foreground = brush.color();
        }

        painter->setPen(foreground);
        QRect boundingRect;
        const bool watchOnly = index.data(TransactionTableModel::WatchonlyRole).toBool();
        const QFontMetrics metrics(painter->font());
        const QString addressText = metrics.elidedText(address, Qt::ElideMiddle,
            qMax(0, addressRect.width() - (watchOnly ? 21 : 0)));
        painter->drawText(addressRect, Qt::AlignLeft | Qt::AlignVCenter, addressText, &boundingRect);

        if (watchOnly)
        {
            QIcon iconWatchonly = qvariant_cast<QIcon>(index.data(TransactionTableModel::WatchonlyDecorationRole));
            QRect watchonlyRect(boundingRect.right() + 5, mainRect.top()+ypad+halfheight, 16, halfheight);
            iconWatchonly.paint(painter, watchonlyRect);
        }

        if(amount < 0)
        {
            foreground = COLOR_NEGATIVE;
        }
        else if(!confirmed)
        {
            foreground = COLOR_UNCONFIRMED;
        }
        else
        {
            foreground = option.palette.color(QPalette::Text);
        }
        painter->setPen(foreground);
        QString amountText = JotcoinUnits::formatWithUnit(unit, amount, true, JotcoinUnits::separatorAlways);
        if(!confirmed)
        {
            amountText = QString("[") + amountText + QString("]");
        }
        painter->drawText(amountRect, Qt::AlignRight|Qt::AlignVCenter, amountText);

        painter->setPen(option.palette.color(QPalette::Text));
        const int dateWidth = qMax(0, amountRect.width() - metrics.boundingRect(amountText).width() - 8);
        QRect dateRect = amountRect;
        dateRect.setWidth(dateWidth);
        painter->drawText(dateRect, Qt::AlignLeft | Qt::AlignVCenter,
            metrics.elidedText(GUIUtil::dateTimeStr(date), Qt::ElideRight, dateWidth));

        painter->restore();
    }

    inline QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
    {
        return QSize(rowHeight, rowHeight);
    }

    int unit;
    int rowHeight{DECORATION_SIZE};
    const PlatformStyle *platformStyle;

};
#include "overviewpage.moc"

OverviewPage::OverviewPage(const PlatformStyle *platformStyle, QWidget *parent) :
    QWidget(parent),
    ui(new Ui::OverviewPage),
    clientModel(0),
    walletModel(0),
    currentBalance(-1),
    currentUnconfirmedBalance(-1),
    currentImmatureBalance(-1),
    currentWatchOnlyBalance(-1),
    currentWatchUnconfBalance(-1),
    currentWatchImmatureBalance(-1),
    txdelegate(new TxViewDelegate(platformStyle, this))
{
    ui->setupUi(this);
    ui->topLayout->setContentsMargins(8, 0, 8, 0);
    ui->topLayout->insertStretch(1, 2);
    ui->topLayout->insertStretch(ui->topLayout->indexOf(ui->activityCard), 2);
    ui->availableLabel->setStyleSheet("font-size: 17px; font-weight: 600;");
    ui->labelBalance->setStyleSheet("font-size: 39px;");
    ui->balanceMetrics->setHorizontalSpacing(12);
    ui->balanceMetrics->setVerticalSpacing(5);
    for (auto* label : {ui->pendingLabel, ui->totalLabel, ui->labelImmatureText}) {
        label->setStyleSheet("font-size: 14px;");
        label->setWordWrap(true);
    }
    for (auto* label : {ui->labelUnconfirmed, ui->labelTotal, ui->labelImmature}) {
        label->setStyleSheet("font-size: 16px;");
        label->setWordWrap(true);
    }
    ui->labelImmature->hide();
    ui->labelImmatureText->hide();
    ui->balanceLayout->setContentsMargins(4, 0, 4, 0);
    ui->activityLayout->setContentsMargins(4, 0, 4, 0);
    ui->balanceHeading->removeWidget(ui->labelWalletStatus);
    ui->balanceHeading->setStretch(0, 0);
    ui->balanceHeading->setAlignment(Qt::AlignHCenter);
    ui->balanceHeading->setSpacing(6);
    auto* hideBalance = new QToolButton(ui->balanceCard);
    hideBalance->setToolButtonStyle(Qt::ToolButtonIconOnly);
    hideBalance->setIcon(platformStyle->SingleColorIcon(":/icons/eye_minus"));
    hideBalance->setIconSize(QSize(16, 16));
    hideBalance->setFixedSize(28, 26);
    hideBalance->setAccessibleName(tr("Hide Balance"));
    hideBalance->setToolTip(tr("Hide Balance and show the Jotcoin logo"));
    hideBalance->setCursor(Qt::PointingHandCursor);
    ui->balanceHeading->addWidget(hideBalance, 0, Qt::AlignVCenter);
    connect(hideBalance, &QToolButton::clicked, this, [this] {
        if (auto* face = CoinFace::forWidget(this))
            face->hideBalance();
    });
    ui->balanceLayout->insertWidget(2, CoinArtwork::sectionRule(this));
    ui->activityLayout->insertWidget(0, CoinArtwork::sectionRule(this));
    ui->topLayout->insertWidget(ui->topLayout->count() - 1, ui->labelWalletStatus, 0, Qt::AlignHCenter);
    ui->topLayout->setStretch(ui->topLayout->count() - 1, 1);
    for (auto* label : {ui->labelBalance, ui->pendingLabel, ui->labelUnconfirmed, ui->totalLabel,
                        ui->labelTotal, ui->labelImmatureText, ui->labelImmature,
                        ui->activityHeading, ui->emptyActivity})
        label->setAlignment(Qt::AlignHCenter);
    CoinArtwork::integrateViewport(ui->listTransactions);
    ui->listTransactions->setAlternatingRowColors(false);
    ui->watchBalances->hide();
    ui->labelAlerts->hide();
    ui->listTransactions->setItemDelegate(txdelegate);
    ui->listTransactions->setFixedHeight(RECENT_TRANSACTION_LIMIT * DECORATION_SIZE + 4);
    ui->listTransactions->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->listTransactions->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->listTransactions->setMouseTracking(true);
    ui->listTransactions->setAttribute(Qt::WA_MacShowFocusRect, false);

    connect(ui->listTransactions, SIGNAL(clicked(QModelIndex)), this, SLOT(handleTransactionClicked(QModelIndex)));

    // start with displaying the "out of sync" warnings
    showOutOfSyncWarning(true);
    connect(ui->labelWalletStatus, SIGNAL(clicked()), this, SLOT(handleOutOfSyncWarningClicks()));
}

void OverviewPage::setCompact(bool compact)
{
    ui->topLayout->setSpacing(compact ? 4 : 10);
    ui->balanceLayout->setSpacing(compact ? 3 : 8);
    ui->activityLayout->setSpacing(compact ? 2 : 6);
    const int rowHeight = compact ? COMPACT_TRANSACTION_HEIGHT : DECORATION_SIZE;
    if (txdelegate->rowHeight != rowHeight) {
        txdelegate->rowHeight = rowHeight;
        ui->labelBalance->setStyleSheet(compact ? QStringLiteral("font-size: 29px;") : QStringLiteral("font-size: 39px;"));
        ui->listTransactions->setFixedHeight(RECENT_TRANSACTION_LIMIT * rowHeight + 4);
        ui->listTransactions->doItemsLayout();
    }
}

void OverviewPage::handleTransactionClicked(const QModelIndex &index)
{
    if(filter)
        Q_EMIT transactionClicked(filter->mapToSource(index));
}

void OverviewPage::handleOutOfSyncWarningClicks()
{
    Q_EMIT outOfSyncWarningClicked();
}

OverviewPage::~OverviewPage()
{
    delete ui;
}

void OverviewPage::setBalance(const CAmount& balance, const CAmount& unconfirmedBalance, const CAmount& immatureBalance, const CAmount& watchOnlyBalance, const CAmount& watchUnconfBalance, const CAmount& watchImmatureBalance)
{
    int unit = walletModel->getOptionsModel()->getDisplayUnit();
    currentBalance = balance;
    currentUnconfirmedBalance = unconfirmedBalance;
    currentImmatureBalance = immatureBalance;
    currentWatchOnlyBalance = watchOnlyBalance;
    currentWatchUnconfBalance = watchUnconfBalance;
    currentWatchImmatureBalance = watchImmatureBalance;
    ui->labelBalance->setText(JotcoinUnits::formatWithUnit(unit, balance, false, JotcoinUnits::separatorAlways));
    ui->labelUnconfirmed->setText(JotcoinUnits::formatWithUnit(unit, unconfirmedBalance, false, JotcoinUnits::separatorAlways));
    ui->labelImmature->setText(JotcoinUnits::formatWithUnit(unit, immatureBalance, false, JotcoinUnits::separatorAlways));
    ui->labelTotal->setText(JotcoinUnits::formatWithUnit(unit, balance + unconfirmedBalance + immatureBalance, false, JotcoinUnits::separatorAlways));
    ui->labelWatchAvailable->setText(JotcoinUnits::formatWithUnit(unit, watchOnlyBalance, false, JotcoinUnits::separatorAlways));
    ui->labelWatchPending->setText(JotcoinUnits::formatWithUnit(unit, watchUnconfBalance, false, JotcoinUnits::separatorAlways));
    ui->labelWatchImmature->setText(JotcoinUnits::formatWithUnit(unit, watchImmatureBalance, false, JotcoinUnits::separatorAlways));
    ui->labelWatchTotal->setText(JotcoinUnits::formatWithUnit(unit, watchOnlyBalance + watchUnconfBalance + watchImmatureBalance, false, JotcoinUnits::separatorAlways));

    // only show immature (newly mined) balance if it's non-zero, so as not to complicate things
    // for the non-mining users
    bool showImmature = immatureBalance != 0;
    bool showWatchOnlyImmature = watchImmatureBalance != 0;

    ui->balanceMetrics->setColumnStretch(2, showImmature ? 1 : 0);
    ui->labelImmature->setVisible(showImmature);
    ui->labelImmatureText->setVisible(showImmature);
    ui->labelWatchImmature->setVisible(showWatchOnlyImmature);
    ui->watchImmature->setVisible(showWatchOnlyImmature);
}

// show/hide watch-only labels
void OverviewPage::updateWatchOnlyLabels(bool showWatchOnly)
{
    ui->watchBalances->setVisible(showWatchOnly);
}

void OverviewPage::setClientModel(ClientModel *model)
{
    this->clientModel = model;
    if(model)
    {
        // Show warning if this is a prerelease version
        connect(model, SIGNAL(alertsChanged(QString)), this, SLOT(updateAlerts(QString)));
        updateAlerts(model->getStatusBarWarnings());
    }
}

void OverviewPage::setWalletModel(WalletModel *model)
{
    this->walletModel = model;
    if(model && model->getOptionsModel())
    {
        // Set up transaction list
        filter.reset(new TransactionFilterProxy());
        filter->setSourceModel(model->getTransactionTableModel());
        filter->setLimit(RECENT_TRANSACTION_LIMIT);
        filter->setDynamicSortFilter(true);
        filter->setSortRole(Qt::EditRole);
        filter->setShowInactive(false);
        filter->sort(TransactionTableModel::Date, Qt::DescendingOrder);

        const auto updatePreview = [this] {
            const bool hasTransactions = filter && filter->rowCount() > 0;
            ui->emptyActivity->setVisible(!hasTransactions);
            ui->listTransactions->setVisible(hasTransactions);
        };
        connect(filter.get(), &QAbstractItemModel::rowsInserted, this, updatePreview);
        connect(filter.get(), &QAbstractItemModel::rowsRemoved, this, updatePreview);
        connect(filter.get(), &QAbstractItemModel::modelReset, this, updatePreview);
        ui->listTransactions->setModel(filter.get());
        updatePreview();
        ui->listTransactions->setModelColumn(TransactionTableModel::ToAddress);

        // Keep up to date with wallet
        setBalance(model->getBalance(), model->getUnconfirmedBalance(), model->getImmatureBalance(),
                   model->getWatchBalance(), model->getWatchUnconfirmedBalance(), model->getWatchImmatureBalance());
        connect(model, SIGNAL(balanceChanged(CAmount,CAmount,CAmount,CAmount,CAmount,CAmount)), this, SLOT(setBalance(CAmount,CAmount,CAmount,CAmount,CAmount,CAmount)));

        connect(model->getOptionsModel(), SIGNAL(displayUnitChanged(int)), this, SLOT(updateDisplayUnit()));

        updateWatchOnlyLabels(model->haveWatchOnly());
        connect(model, SIGNAL(notifyWatchonlyChanged(bool)), this, SLOT(updateWatchOnlyLabels(bool)));
    }

    // update the display unit, to not use the default ("JOT")
    updateDisplayUnit();
}

void OverviewPage::updateDisplayUnit()
{
    if(walletModel && walletModel->getOptionsModel())
    {
        if(currentBalance != -1)
            setBalance(currentBalance, currentUnconfirmedBalance, currentImmatureBalance,
                       currentWatchOnlyBalance, currentWatchUnconfBalance, currentWatchImmatureBalance);

        // Update txdelegate->unit with the current unit
        txdelegate->unit = walletModel->getOptionsModel()->getDisplayUnit();

        ui->listTransactions->update();
    }
}

void OverviewPage::updateAlerts(const QString &warnings)
{
    this->ui->labelAlerts->setVisible(!warnings.isEmpty());
    this->ui->labelAlerts->setText(warnings);
}

void OverviewPage::showOutOfSyncWarning(bool fShow)
{
    ui->labelWalletStatus->setVisible(fShow);

}
