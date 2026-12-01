// Copyright (c) 2011-2016 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "receivecoinsdialog.h"

#include <QResizeEvent>
#include "coinface.h"
#include "ui_receivecoinsdialog.h"

#include "addressbookpage.h"
#include "addresstablemodel.h"
#include "jotcoinunits.h"
#include "guiutil.h"
#include "optionsmodel.h"
#include "platformstyle.h"
#include "receiverequestdialog.h"
#include "recentrequeststablemodel.h"
#include "walletmodel.h"

#include <QAction>
#include <QCursor>
#include <QItemSelection>
#include <QHeaderView>
#include <QMessageBox>
#include <QScrollBar>
#include <QTextDocument>

ReceiveCoinsDialog::ReceiveCoinsDialog(const PlatformStyle *_platformStyle, QWidget *parent) :
    QDialog(parent),
    ui(new Ui::ReceiveCoinsDialog),
    model(0),
    platformStyle(_platformStyle)
{
    ui->setupUi(this);
    ui->frame->setFrameShape(QFrame::NoFrame);
    ui->frame2->setFrameShape(QFrame::NoFrame);
    ui->verticalLayout_2->setContentsMargins(2, 2, 2, 2);
    ui->verticalLayout_3->setContentsMargins(2, 2, 2, 2);
    ui->verticalLayout->setContentsMargins(6, 9, 6, 0);
    ui->verticalLayout->setSpacing(6);
    ui->verticalLayout_3->setSpacing(4);
    ui->gridLayout->setVerticalSpacing(4);
    ui->label_4->hide();
    ui->label_7->hide();
    ui->verticalSpacer_2->changeSize(0, 0, QSizePolicy::Minimum, QSizePolicy::Minimum);
    ui->horizontalSpacer->changeSize(0, 0, QSizePolicy::Minimum, QSizePolicy::Minimum);
    ui->label_5->setWordWrap(true);
    ui->label_5->hide();
    auto* requestHeading = new QLabel(tr("New payment request"), ui->frame2);
    requestHeading->setProperty("coinRole", "heading");
    requestHeading->setAlignment(Qt::AlignCenter);
    ui->verticalLayout_3->insertWidget(0, requestHeading);
    ui->verticalLayout->insertWidget(1, CoinArtwork::sectionRule(this));
    ui->receiveButton->setMinimumWidth(0);
    ui->reqLabel->setPlaceholderText(tr("Optional label"));
    ui->reqMessage->setPlaceholderText(tr("Optional message"));
    ui->gridLayout->removeItem(ui->horizontalLayout);
    ui->verticalLayout_3->addLayout(ui->horizontalLayout);
    ui->label_6->setProperty("coinRole", "heading");
    ui->label_6->setText(tr("Payment history"));
    ui->label_6->setAlignment(Qt::AlignCenter);
    ui->verticalLayout_2->setSpacing(6);
    ui->verticalLayout_2->setStretchFactor(ui->recentRequestsView, 1);
    ui->horizontalLayout_2->setSpacing(8);
    ui->showRequestButton->hide();
    ui->removeRequestButton->hide();
    ui->horizontalLayout->setAlignment(Qt::AlignHCenter);
    ui->horizontalLayout_2->setAlignment(Qt::AlignHCenter);
    CoinArtwork::integrateViewport(ui->recentRequestsView);
    ui->recentRequestsView->horizontalHeader()->setObjectName("coinListHeader");
    ui->receiveButton->setProperty("coinPrimary", true);
    for (auto* label : {ui->label_2, ui->label, ui->label_3}) {
        label->setAlignment(Qt::AlignCenter);
        QString text = label->text();
        if (text.endsWith(QLatin1Char(':'))) {
            text.chop(1);
            label->setText(text);
        }
    }
    ui->gridLayout->addWidget(ui->label_2, 0, 0, 1, 3);
    ui->gridLayout->addWidget(ui->reqLabel, 1, 0, 1, 3);
    ui->gridLayout->addWidget(ui->label, 2, 0, 1, 3);
    ui->gridLayout->addWidget(ui->reqAmount, 3, 0, 1, 3, Qt::AlignHCenter);
    ui->gridLayout->addWidget(ui->label_3, 4, 0, 1, 3);
    ui->gridLayout->addWidget(ui->reqMessage, 5, 0, 1, 3);
    ui->gridLayout->addWidget(ui->reuseAddress, 6, 0, 1, 3, Qt::AlignHCenter);
    for (auto* field : {ui->reqLabel, ui->reqMessage}) {
        field->setAlignment(Qt::AlignHCenter);
        field->setMinimumHeight(28);
    }
    ui->reqAmount->setMinimumHeight(28);
    for (auto* button : {ui->receiveButton, ui->clearButton})
        button->setMinimumHeight(30);
    ui->horizontalLayout->setSpacing(8);
    ui->recentRequestsView->setMinimumHeight(56);
    auto* empty = new QLabel(tr("No payment requests yet"), ui->frame);
    empty->setAlignment(Qt::AlignCenter);
    empty->setProperty("coinRole", "muted");
    ui->verticalLayout_2->insertWidget(ui->verticalLayout_2->indexOf(ui->recentRequestsView), empty, 1);
    ui->recentRequestsView->hide();
    connect(this, &ReceiveCoinsDialog::requestHistoryChanged, this, [this, empty](bool hasRequests) {
        empty->setVisible(!hasRequests);
        ui->recentRequestsView->setVisible(hasRequests);
        ui->showRequestButton->setVisible(hasRequests);
        ui->removeRequestButton->setVisible(hasRequests);
    });
    ui->recentRequestsView->setShowGrid(false);
    ui->reuseAddress->setText(tr("R&euse a receiving address"));

    if (!_platformStyle->getImagesOnButtons()) {
        ui->clearButton->setIcon(QIcon());
        ui->receiveButton->setIcon(QIcon());
        ui->showRequestButton->setIcon(QIcon());
        ui->removeRequestButton->setIcon(QIcon());
    } else {
        ui->clearButton->setIcon(_platformStyle->SingleColorIcon(":/icons/remove"));
        ui->receiveButton->setIcon(_platformStyle->SingleColorIcon(":/icons/receiving_addresses"));
        ui->showRequestButton->setIcon(_platformStyle->SingleColorIcon(":/icons/edit"));
        ui->removeRequestButton->setIcon(_platformStyle->SingleColorIcon(":/icons/remove"));
    }

    // context menu actions
    QAction *copyURIAction = new QAction(tr("Copy URI"), this);
    QAction *copyLabelAction = new QAction(tr("Copy label"), this);
    QAction *copyMessageAction = new QAction(tr("Copy message"), this);
    QAction *copyAmountAction = new QAction(tr("Copy amount"), this);

    // context menu
    contextMenu = new QMenu(this);
    contextMenu->addAction(copyURIAction);
    contextMenu->addAction(copyLabelAction);
    contextMenu->addAction(copyMessageAction);
    contextMenu->addAction(copyAmountAction);

    // context menu signals
    connect(ui->recentRequestsView, SIGNAL(customContextMenuRequested(QPoint)), this, SLOT(showMenu(QPoint)));
    connect(copyURIAction, SIGNAL(triggered()), this, SLOT(copyURI()));
    connect(copyLabelAction, SIGNAL(triggered()), this, SLOT(copyLabel()));
    connect(copyMessageAction, SIGNAL(triggered()), this, SLOT(copyMessage()));
    connect(copyAmountAction, SIGNAL(triggered()), this, SLOT(copyAmount()));

    connect(ui->clearButton, SIGNAL(clicked()), this, SLOT(clear()));
}

void ReceiveCoinsDialog::setModel(WalletModel *_model)
{
    this->model = _model;

    if(_model && _model->getOptionsModel())
    {
        _model->getRecentRequestsTableModel()->sort(RecentRequestsTableModel::Date, Qt::DescendingOrder);
        connect(_model->getOptionsModel(), SIGNAL(displayUnitChanged(int)), this, SLOT(updateDisplayUnit()));
        updateDisplayUnit();

        QTableView* tableView = ui->recentRequestsView;

        tableView->verticalHeader()->hide();
        tableView->verticalHeader()->setDefaultSectionSize(27);
        tableView->setModel(_model->getRecentRequestsTableModel());
        tableView->setAlternatingRowColors(false);
        auto* requests = _model->getRecentRequestsTableModel();
        const auto refresh = [this, requests] {
            Q_EMIT requestHistoryChanged(requests->rowCount(QModelIndex()) > 0);
        };
        connect(requests, &QAbstractItemModel::rowsInserted, this, refresh);
        connect(requests, &QAbstractItemModel::rowsRemoved, this, refresh);
        connect(requests, &QAbstractItemModel::modelReset, this, refresh);
        refresh();
        tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
        tableView->setSelectionMode(QAbstractItemView::ContiguousSelection);
        auto* header = tableView->horizontalHeader();
        header->setMinimumSectionSize(30);
        header->setSectionResizeMode(QHeaderView::Stretch);
        header->setSectionResizeMode(RecentRequestsTableModel::Date, QHeaderView::Interactive);
        tableView->setColumnWidth(RecentRequestsTableModel::Date, 118);
        header->setSectionResizeMode(RecentRequestsTableModel::Amount, QHeaderView::ResizeToContents);

        connect(tableView->selectionModel(),
            SIGNAL(selectionChanged(QItemSelection, QItemSelection)), this,
            SLOT(recentRequestsView_selectionChanged(QItemSelection, QItemSelection)));

    }
}

ReceiveCoinsDialog::~ReceiveCoinsDialog()
{
    delete ui;
}

void ReceiveCoinsDialog::resizeEvent(QResizeEvent* event)
{
    QDialog::resizeEvent(event);
    const int inset = qMax(6, (event->size().width() - 480) / 2);
    ui->verticalLayout->setContentsMargins(inset, 9, inset, 0);
}

void ReceiveCoinsDialog::clear()
{
    ui->reqAmount->clear();
    ui->reqLabel->setText("");
    ui->reqMessage->setText("");
    ui->reuseAddress->setChecked(false);
    updateDisplayUnit();
}

void ReceiveCoinsDialog::reject()
{
    clear();
}

void ReceiveCoinsDialog::accept()
{
    clear();
}

void ReceiveCoinsDialog::updateDisplayUnit()
{
    if(model && model->getOptionsModel())
    {
        ui->reqAmount->setDisplayUnit(model->getOptionsModel()->getDisplayUnit());
    }
}

void ReceiveCoinsDialog::on_receiveButton_clicked()
{
    if(!model || !model->getOptionsModel() || !model->getAddressTableModel() || !model->getRecentRequestsTableModel())
        return;

    QString address;
    QString label = ui->reqLabel->text();
    if(ui->reuseAddress->isChecked())
    {
        /* Choose existing receiving address */
        AddressBookPage dlg(platformStyle, AddressBookPage::ForSelection, AddressBookPage::ReceivingTab, this);
        dlg.setModel(model->getAddressTableModel());
        if(CoinFace::execDialog(dlg))
        {
            address = dlg.getReturnValue();
            if(label.isEmpty()) /* If no label provided, use the previously used label */
            {
                label = model->getAddressTableModel()->labelForAddress(address);
            }
        } else {
            return;
        }
    } else {
        /* Generate new receiving address */
        address = model->getAddressTableModel()->addRow(AddressTableModel::Receive, label, "");
    }
    if (address.isEmpty()) {
        CoinFace::warning(this, tr("Receive"), tr("A receiving address could not be generated."));
        return;
    }
    SendCoinsRecipient info(address, label,
        ui->reqAmount->value(), ui->reqMessage->text());
    ReceiveRequestDialog *dialog = new ReceiveRequestDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setModel(model->getOptionsModel());
    dialog->setInfo(info);
    CoinFace::openDialog(dialog);
    clear();

    /* Store request for later reference */
    model->getRecentRequestsTableModel()->addNewRequest(info);
}

void ReceiveCoinsDialog::on_recentRequestsView_doubleClicked(const QModelIndex &index)
{
    const RecentRequestsTableModel *submodel = model->getRecentRequestsTableModel();
    ReceiveRequestDialog *dialog = new ReceiveRequestDialog(this);
    dialog->setModel(model->getOptionsModel());
    dialog->setInfo(submodel->entry(index.row()).recipient);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    CoinFace::openDialog(dialog);
}

void ReceiveCoinsDialog::recentRequestsView_selectionChanged(const QItemSelection &selected, const QItemSelection &deselected)
{
    // Enable Show/Remove buttons only if anything is selected.
    bool enable = !ui->recentRequestsView->selectionModel()->selectedRows().isEmpty();
    ui->showRequestButton->setEnabled(enable);
    ui->removeRequestButton->setEnabled(enable);
}

void ReceiveCoinsDialog::on_showRequestButton_clicked()
{
    if(!model || !model->getRecentRequestsTableModel() || !ui->recentRequestsView->selectionModel())
        return;
    QModelIndexList selection = ui->recentRequestsView->selectionModel()->selectedRows();

    Q_FOREACH (const QModelIndex& index, selection) {
        on_recentRequestsView_doubleClicked(index);
    }
}

void ReceiveCoinsDialog::on_removeRequestButton_clicked()
{
    if(!model || !model->getRecentRequestsTableModel() || !ui->recentRequestsView->selectionModel())
        return;
    QModelIndexList selection = ui->recentRequestsView->selectionModel()->selectedRows();
    if(selection.empty())
        return;
    // correct for selection mode ContiguousSelection
    QModelIndex firstIndex = selection.at(0);
    model->getRecentRequestsTableModel()->removeRows(firstIndex.row(), selection.length(), firstIndex.parent());
}


void ReceiveCoinsDialog::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Return)
    {
        // press return -> submit form
        if (ui->reqLabel->hasFocus() || ui->reqAmount->hasFocus() || ui->reqMessage->hasFocus())
        {
            event->ignore();
            on_receiveButton_clicked();
            return;
        }
    }

    this->QDialog::keyPressEvent(event);
}

QModelIndex ReceiveCoinsDialog::selectedRow()
{
    if(!model || !model->getRecentRequestsTableModel() || !ui->recentRequestsView->selectionModel())
        return QModelIndex();
    QModelIndexList selection = ui->recentRequestsView->selectionModel()->selectedRows();
    if(selection.empty())
        return QModelIndex();
    // correct for selection mode ContiguousSelection
    QModelIndex firstIndex = selection.at(0);
    return firstIndex;
}

// copy column of selected row to clipboard
void ReceiveCoinsDialog::copyColumnToClipboard(int column)
{
    QModelIndex firstIndex = selectedRow();
    if (!firstIndex.isValid()) {
        return;
    }
    GUIUtil::setClipboard(model->getRecentRequestsTableModel()->data(firstIndex.child(firstIndex.row(), column), Qt::EditRole).toString());
}

// context menu
void ReceiveCoinsDialog::showMenu(const QPoint &point)
{
    if (!selectedRow().isValid()) {
        return;
    }
    contextMenu->exec(QCursor::pos());
}

// context menu action: copy URI
void ReceiveCoinsDialog::copyURI()
{
    QModelIndex sel = selectedRow();
    if (!sel.isValid()) {
        return;
    }

    const RecentRequestsTableModel * const submodel = model->getRecentRequestsTableModel();
    const QString uri = GUIUtil::formatJotcoinURI(submodel->entry(sel.row()).recipient);
    GUIUtil::setClipboard(uri);
}

// context menu action: copy label
void ReceiveCoinsDialog::copyLabel()
{
    copyColumnToClipboard(RecentRequestsTableModel::Label);
}

// context menu action: copy message
void ReceiveCoinsDialog::copyMessage()
{
    copyColumnToClipboard(RecentRequestsTableModel::Message);
}

// context menu action: copy amount
void ReceiveCoinsDialog::copyAmount()
{
    copyColumnToClipboard(RecentRequestsTableModel::Amount);
}
