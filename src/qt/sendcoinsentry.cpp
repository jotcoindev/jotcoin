// Copyright (c) 2011-2016 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "sendcoinsentry.h"
#include "coinface.h"
#include "ui_sendcoinsentry.h"

#include "addressbookpage.h"
#include "addresstablemodel.h"
#include "guiutil.h"
#include "optionsmodel.h"
#include "platformstyle.h"
#include "walletmodel.h"

#include <QApplication>
#include <QClipboard>

SendCoinsEntry::SendCoinsEntry(const PlatformStyle *_platformStyle, QWidget *parent) :
    QStackedWidget(parent),
    ui(new Ui::SendCoinsEntry),
    model(0),
    platformStyle(_platformStyle)
{
    ui->setupUi(this);
    ui->line->hide();
    for (auto* label : {ui->payToLabel, ui->labellLabel, ui->amountLabel}) {
        QString text = label->text();
        if (text.endsWith(QLatin1Char(':'))) {
            text.chop(1);
            label->setText(text);
        }
    }
    auto* form = ui->gridLayout;
    form->setContentsMargins(0, 2, 0, 2);
    form->setVerticalSpacing(3);
    form->removeItem(ui->payToLayout);
    ui->payToLayout->setParent(nullptr);
    form->removeWidget(ui->payToLabel);
    ui->payToLayout->removeWidget(ui->payTo);
    ui->payToLayout->insertWidget(0, ui->payToLabel);
    ui->payToLayout->setSpacing(5);
    form->addLayout(ui->payToLayout, 0, 0, 1, 2, Qt::AlignHCenter);
    form->addWidget(ui->payTo, 1, 0, 1, 2);
    form->addWidget(ui->labellLabel, 2, 0, 1, 2, Qt::AlignHCenter);
    form->addWidget(ui->addAsLabel, 3, 0, 1, 2);
    form->addWidget(ui->amountLabel, 4, 0, 1, 2, Qt::AlignHCenter);
    form->removeItem(ui->horizontalLayoutAmount);
    ui->horizontalLayoutAmount->setParent(nullptr);
    ui->horizontalLayoutAmount->setDirection(QBoxLayout::TopToBottom);
    ui->horizontalLayoutAmount->setStretch(1, 0);
    ui->horizontalLayoutAmount->setSpacing(4);
    ui->horizontalLayoutAmount->setAlignment(ui->payAmount, Qt::AlignHCenter);
    ui->horizontalLayoutAmount->setAlignment(ui->checkboxSubtractFeeFromAmount, Qt::AlignHCenter);
    form->addLayout(ui->horizontalLayoutAmount, 5, 0, 1, 2, Qt::AlignHCenter);
    form->addWidget(ui->messageLabel, 6, 0, 1, 2, Qt::AlignHCenter);
    form->addWidget(ui->messageTextLabel, 7, 0, 1, 2);
    ui->messageTextLabel->setAlignment(Qt::AlignCenter);
    ui->messageTextLabel->setWordWrap(true);
    for (auto* request : {ui->SendCoins_UnauthenticatedPaymentRequest, ui->SendCoins_AuthenticatedPaymentRequest})
        request->layout()->setContentsMargins(1, 4, 1, 4);
    for (auto* action : {ui->addressBookButton, ui->pasteButton, ui->deleteButton}) {
        action->setAccessibleName(action->toolTip());
        action->setMinimumSize(27, 25);
    }
    for (auto* field : {static_cast<QLineEdit*>(ui->payTo), ui->addAsLabel}) {
        field->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        field->setMinimumHeight(28);
        field->setAlignment(Qt::AlignHCenter);
    }
    ui->payAmount->setMinimumHeight(28);
    ui->payTo_is->setWordWrap(true);
    ui->payTo_s->setWordWrap(true);

    ui->addressBookButton->setIcon(platformStyle->SingleColorIcon(":/icons/address-book"));
    ui->pasteButton->setIcon(platformStyle->SingleColorIcon(":/icons/editpaste"));
    ui->deleteButton->setIcon(platformStyle->SingleColorIcon(":/icons/remove"));
    ui->deleteButton_is->setIcon(platformStyle->SingleColorIcon(":/icons/remove"));
    ui->deleteButton_s->setIcon(platformStyle->SingleColorIcon(":/icons/remove"));

    setCurrentWidget(ui->SendCoins);

    if (platformStyle->getUseExtraSpacing())
        ui->payToLayout->setSpacing(4);
    ui->addAsLabel->setPlaceholderText(tr("Enter a label for this address to add it to your address book"));

    // normal bitcoin address field
    GUIUtil::setupAddressWidget(ui->payTo, this);
    // just a label for displaying bitcoin address(es)
    ui->payTo_is->setFont(GUIUtil::fixedPitchFont());

    // Connect signals
    connect(ui->payAmount, SIGNAL(valueChanged()), this, SIGNAL(payAmountChanged()));
    connect(ui->checkboxSubtractFeeFromAmount, SIGNAL(toggled(bool)), this, SIGNAL(subtractFeeFromAmountChanged()));
    connect(ui->deleteButton, SIGNAL(clicked()), this, SLOT(deleteClicked()));
    connect(ui->deleteButton_is, SIGNAL(clicked()), this, SLOT(deleteClicked()));
    connect(ui->deleteButton_s, SIGNAL(clicked()), this, SLOT(deleteClicked()));
}

SendCoinsEntry::~SendCoinsEntry()
{
    delete ui;
}

void SendCoinsEntry::on_pasteButton_clicked()
{
    // Paste text from clipboard into recipient field
    ui->payTo->setText(QApplication::clipboard()->text());
}

void SendCoinsEntry::on_addressBookButton_clicked()
{
    if(!model)
        return;
    AddressBookPage dlg(platformStyle, AddressBookPage::ForSelection, AddressBookPage::SendingTab, this);
    dlg.setModel(model->getAddressTableModel());
    if(CoinFace::execDialog(dlg))
    {
        ui->payTo->setText(dlg.getReturnValue());
        ui->payAmount->setFocus();
    }
}

void SendCoinsEntry::on_payTo_textChanged(const QString &address)
{
    updateLabel(address);
}

void SendCoinsEntry::setModel(WalletModel *_model)
{
    this->model = _model;

    if (_model && _model->getOptionsModel())
        connect(_model->getOptionsModel(), SIGNAL(displayUnitChanged(int)), this, SLOT(updateDisplayUnit()));

    clear();
}

void SendCoinsEntry::clear()
{
    // clear UI elements for normal payment
    ui->payTo->clear();
    ui->addAsLabel->clear();
    ui->payAmount->clear();
    ui->checkboxSubtractFeeFromAmount->setCheckState(Qt::Unchecked);
    ui->messageTextLabel->clear();
    ui->messageTextLabel->hide();
    ui->messageLabel->hide();
    // clear UI elements for unauthenticated payment request
    ui->payTo_is->clear();
    ui->memoTextLabel_is->clear();
    ui->payAmount_is->clear();
    // clear UI elements for authenticated payment request
    ui->payTo_s->clear();
    ui->memoTextLabel_s->clear();
    ui->payAmount_s->clear();

    // update the display unit, to not use the default ("JOT")
    updateDisplayUnit();
}

void SendCoinsEntry::deleteClicked()
{
    Q_EMIT removeEntry(this);
}

bool SendCoinsEntry::validate()
{
    if (!model)
        return false;

    // Check input validity
    bool retval = true;

    if (!model->validateAddress(ui->payTo->text()))
    {
        ui->payTo->setValid(false);
        retval = false;
    }

    if (!ui->payAmount->validate())
    {
        retval = false;
    }

    // Sending a zero amount is invalid
    if (ui->payAmount->value(0) <= 0)
    {
        ui->payAmount->setValid(false);
        retval = false;
    }

    // Reject dust outputs:
    if (retval && GUIUtil::isDust(ui->payTo->text(), ui->payAmount->value())) {
        ui->payAmount->setValid(false);
        retval = false;
    }

    return retval;
}

SendCoinsRecipient SendCoinsEntry::getValue()
{

    // Normal payment
    recipient.address = ui->payTo->text();
    recipient.label = ui->addAsLabel->text();
    recipient.amount = ui->payAmount->value();
    recipient.message = ui->messageTextLabel->text();
    recipient.fSubtractFeeFromAmount = (ui->checkboxSubtractFeeFromAmount->checkState() == Qt::Checked);

    return recipient;
}

QWidget *SendCoinsEntry::setupTabChain(QWidget *prev)
{
    QWidget::setTabOrder(prev, ui->payTo);
    QWidget::setTabOrder(ui->payTo, ui->addAsLabel);
    QWidget *w = ui->payAmount->setupTabChain(ui->addAsLabel);
    QWidget::setTabOrder(w, ui->checkboxSubtractFeeFromAmount);
    QWidget::setTabOrder(ui->checkboxSubtractFeeFromAmount, ui->addressBookButton);
    QWidget::setTabOrder(ui->addressBookButton, ui->pasteButton);
    QWidget::setTabOrder(ui->pasteButton, ui->deleteButton);
    return ui->deleteButton;
}

void SendCoinsEntry::setValue(const SendCoinsRecipient &value)
{
    recipient = value;

    // message
    ui->messageTextLabel->setText(recipient.message);
    ui->messageTextLabel->setVisible(!recipient.message.isEmpty());
    ui->messageLabel->setVisible(!recipient.message.isEmpty());

    ui->addAsLabel->clear();
    ui->payTo->setText(recipient.address); // this may set a label from addressbook
    if (!recipient.label.isEmpty()) // if a label had been set from the addressbook, don't overwrite with an empty label
        ui->addAsLabel->setText(recipient.label);
    ui->payAmount->setValue(recipient.amount);
}

void SendCoinsEntry::setAddress(const QString &address)
{
    ui->payTo->setText(address);
    ui->payAmount->setFocus();
}

bool SendCoinsEntry::isClear()
{
    return ui->payTo->text().isEmpty() && ui->payTo_is->text().isEmpty() && ui->payTo_s->text().isEmpty();
}

void SendCoinsEntry::setFocus()
{
    ui->payTo->setFocus();
}

void SendCoinsEntry::updateDisplayUnit()
{
    if(model && model->getOptionsModel())
    {
        // Update payAmount with the current unit
        ui->payAmount->setDisplayUnit(model->getOptionsModel()->getDisplayUnit());
        ui->payAmount_is->setDisplayUnit(model->getOptionsModel()->getDisplayUnit());
        ui->payAmount_s->setDisplayUnit(model->getOptionsModel()->getDisplayUnit());
    }
}

bool SendCoinsEntry::updateLabel(const QString &address)
{
    if(!model)
        return false;

    // Fill in label from address book, if address has an associated label
    QString associatedLabel = model->getAddressTableModel()->labelForAddress(address);
    if(!associatedLabel.isEmpty())
    {
        ui->addAsLabel->setText(associatedLabel);
        return true;
    }

    return false;
}
