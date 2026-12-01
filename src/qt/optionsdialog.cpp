// Copyright (c) 2011-2016 The Bitcoin Core developers
// Copyright (c) 2022 The Soqucoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#if defined(HAVE_CONFIG_H)
#include "config/bitcoin-config.h"
#endif

#include "optionsdialog.h"
#include "coinface.h"
#include "ui_optionsdialog.h"

#include "jotcoinunits.h"
#include "guiconstants.h"
#include "guiutil.h"
#include "optionsmodel.h"

#include "validation.h" // for DEFAULT_SCRIPTCHECK_THREADS and MAX_SCRIPTCHECK_THREADS
#include "netbase.h"
#include "util.h"
#include "txdb.h" // for -dbcache defaults

#ifdef ENABLE_WALLET
#include "wallet/wallet.h" // for CWallet::GetRequiredFee()
#endif

#include <boost/thread.hpp>

#include <QAbstractItemView>
#include <QDataWidgetMapper>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QVBoxLayout>
#include <QDir>
#include <QDesktopServices>
#include <QFile>
#include <QUrl>
#include <QIntValidator>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>

namespace {

QVBoxLayout* centeredSettingsForm(QWidget* tab)
{
    delete tab->layout();
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(8, 6, 8, 8);

    auto* row = new QHBoxLayout;
    row->setSpacing(0);
    auto* panel = new QWidget(tab);
    panel->setMaximumWidth(350);
    auto* form = new QVBoxLayout(panel);
    form->setContentsMargins(0, 0, 0, 0);
    form->setSpacing(8);
    row->addStretch(1);
    row->addWidget(panel, 100);
    row->addStretch(1);
    layout->addLayout(row);
    layout->addStretch();
    return form;
}

void addSettingsField(QVBoxLayout* form, QLabel* label, QWidget* control)
{
    QString text = label->text();
    if (text.endsWith(QLatin1Char(':')))
        text.chop(1);
    label->setText(text);
    label->setAlignment(Qt::AlignCenter);
    label->setWordWrap(true);
    label->setBuddy(control);
    control->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    control->setMinimumHeight(29);
    auto* field = new QVBoxLayout;
    field->setSpacing(3);
    field->addWidget(label);
    field->addWidget(control);
    form->addLayout(field);
}

} // namespace

OptionsDialog::OptionsDialog(QWidget *parent, bool enableWallet) :
    QDialog(parent),
    ui(new Ui::OptionsDialog),
    model(0),
    mapper(0)
{
    ui->setupUi(this);
    setWindowTitle(tr("Settings"));
    setProperty("coinSettings", true);

    /* Main elements init */
    ui->databaseCache->setMinimum(nMinDbCache);
    ui->databaseCache->setMaximum(nMaxDbCache);
    ui->pruneSize->setMinimum(DEFAULT_PRUNE_TARGET_GB);
    ui->threadsScriptVerif->setMinimum(-GetNumCores());
    ui->threadsScriptVerif->setMaximum(MAX_SCRIPTCHECK_THREADS);
    ui->pruneWarning->setVisible(false);
    ui->pruneWarning->setStyleSheet("QLabel { color: #ffab91; }");

    ui->pruneSize->setEnabled(false);
    connect(ui->prune, SIGNAL(toggled(bool)), ui->pruneSize, SLOT(setEnabled(bool)));

    /* Network elements init */
#ifndef USE_UPNP
    ui->mapPortUpnp->setEnabled(false);
#endif

    ui->proxyIp->setEnabled(false);
    ui->proxyPort->setEnabled(false);
    ui->proxyPort->setValidator(new QIntValidator(1, 65535, this));

    ui->proxyIpTor->setEnabled(false);
    ui->proxyPortTor->setEnabled(false);
    ui->proxyPortTor->setValidator(new QIntValidator(1, 65535, this));

    connect(ui->connectSocks, SIGNAL(toggled(bool)), ui->proxyIp, SLOT(setEnabled(bool)));
    connect(ui->connectSocks, SIGNAL(toggled(bool)), ui->proxyPort, SLOT(setEnabled(bool)));
    connect(ui->connectSocks, SIGNAL(toggled(bool)), this, SLOT(updateProxyValidationState()));

    connect(ui->connectSocksTor, SIGNAL(toggled(bool)), ui->proxyIpTor, SLOT(setEnabled(bool)));
    connect(ui->connectSocksTor, SIGNAL(toggled(bool)), ui->proxyPortTor, SLOT(setEnabled(bool)));
    connect(ui->connectSocksTor, SIGNAL(toggled(bool)), this, SLOT(updateProxyValidationState()));

    /* Window elements init */
#ifdef Q_OS_MAC
    /* remove Window tab on Mac */
    ui->tabWidget->removeTab(ui->tabWidget->indexOf(ui->tabWindow));
#endif

    /* remove Wallet tab in case of -disablewallet */
    if (!enableWallet) {
        ui->tabWidget->removeTab(ui->tabWidget->indexOf(ui->tabWallet));
    }

    auto* mainForm = centeredSettingsForm(ui->tabMain);
    mainForm->addWidget(ui->bitcoinAtStartup, 0, Qt::AlignHCenter);
    mainForm->addWidget(ui->prune, 0, Qt::AlignHCenter);
    ui->databaseCache->setSuffix(QStringLiteral(" ") + ui->databaseCacheUnitLabel->text());
    ui->pruneSize->setSuffix(QStringLiteral(" ") + ui->pruneSizeUnitLabel->text());
    ui->databaseCacheUnitLabel->hide();
    ui->pruneSizeUnitLabel->hide();
    addSettingsField(mainForm, new QLabel(tr("Prune size"), ui->tabMain), ui->pruneSize);
    ui->pruneWarning->setAlignment(Qt::AlignCenter);
    ui->pruneWarning->setWordWrap(true);
    mainForm->addWidget(ui->pruneWarning);
    addSettingsField(mainForm, ui->databaseCacheLabel, ui->databaseCache);
    ui->threadsScriptVerifLabel->setText(tr("Script verification &threads"));
    addSettingsField(mainForm, ui->threadsScriptVerifLabel, ui->threadsScriptVerif);
    for (auto* spin : {ui->pruneSize, ui->databaseCache, ui->threadsScriptVerif})
        spin->setAlignment(Qt::AlignHCenter);

    auto* openConfig = new QPushButton(tr("Open Configuration File"), ui->tabMain);
    openConfig->setMinimumHeight(30);
    mainForm->addWidget(openConfig, 0, Qt::AlignHCenter);
    connect(openConfig, &QPushButton::clicked, this, [this] {
        const QString path = GUIUtil::boostPathToQString(GetConfigFile(GetArg("-conf", BITCOIN_CONF_FILENAME)));
        QFile config(path);
        if (!config.exists()) {
            if (!config.open(QIODevice::WriteOnly | QIODevice::Append)) {
                CoinFace::warning(this, tr("Configuration file"), tr("Could not create %1: %2").arg(path, config.errorString()));
                return;
            }
            config.close();
        }
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
            CoinFace::warning(this, tr("Configuration file"), tr("Could not open %1.").arg(path));
    });

    ui->verticalLayout->removeWidget(ui->frame);
    ui->verticalLayout_Bottom->setContentsMargins(0, 3, 0, 3);
    ui->horizontalSpacer_Bottom->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Minimum);
    ui->overriddenByCommandLineInfoLabel->setText(tr("Command-line overrides"));
    ui->overriddenByCommandLineInfoLabel->setProperty("coinRole", "muted");
    ui->overriddenByCommandLineInfoLabel->setAlignment(Qt::AlignCenter);
    ui->overriddenByCommandLineLabel->setAlignment(Qt::AlignCenter);
    ui->overriddenByCommandLineLabel->setWordWrap(true);
    mainForm->addWidget(ui->frame);

    auto* walletForm = centeredSettingsForm(ui->tabWallet);
    ui->groupBox->setAlignment(Qt::AlignHCenter);
    ui->verticalLayout_2->setSpacing(6);
    ui->verticalLayout_2->setAlignment(ui->coinControlFeatures, Qt::AlignHCenter);
    ui->verticalLayout_2->setAlignment(ui->spendZeroConfChange, Qt::AlignHCenter);
    walletForm->addWidget(ui->groupBox);

    auto* networkForm = centeredSettingsForm(ui->tabNetwork);
    const auto networkHeading = [this, networkForm](const QString& text) {
        auto* heading = new QLabel(text, ui->tabNetwork);
        heading->setAlignment(Qt::AlignCenter);
        heading->setProperty("coinRole", "heading");
        networkForm->addWidget(heading);
    };
    networkHeading(tr("Connection settings"));
    networkForm->addWidget(ui->mapPortUpnp, 0, Qt::AlignHCenter);
    networkForm->addWidget(ui->allowIncoming, 0, Qt::AlignHCenter);
    networkForm->addSpacing(4);
    networkHeading(tr("Proxy settings"));
    ui->connectSocks->setText(tr("Use a SOCKS5 &proxy"));
    networkForm->addWidget(ui->connectSocks, 0, Qt::AlignHCenter);
    addSettingsField(networkForm, ui->proxyIpLabel, ui->proxyIp);
    addSettingsField(networkForm, ui->proxyPortLabel, ui->proxyPort);
    ui->proxyActiveNets->setText(tr("Proxy routes"));
    ui->proxyActiveNets->setAlignment(Qt::AlignCenter);
    networkForm->addWidget(ui->proxyActiveNets);
    auto* routes = new QHBoxLayout;
    routes->setSpacing(9);
    routes->addStretch();
    ui->proxyReachIPv4->setText(ui->proxyReachIPv4Label->text());
    ui->proxyReachIPv6->setText(ui->proxyReachIPv6Label->text());
    ui->proxyReachTor->setText(ui->proxyReachTorLabel->text());
    for (auto* label : {ui->proxyReachIPv4Label, ui->proxyReachIPv6Label, ui->proxyReachTorLabel})
        label->hide();
    for (auto* route : {ui->proxyReachIPv4, ui->proxyReachIPv6, ui->proxyReachTor})
        routes->addWidget(route);
    routes->addStretch();
    networkForm->addLayout(routes);
    networkForm->addSpacing(4);
    ui->connectSocksTor->setText(tr("Use a separate SOCKS5 proxy for &Tor"));
    networkForm->addWidget(ui->connectSocksTor, 0, Qt::AlignHCenter);
    addSettingsField(networkForm, ui->proxyIpTorLabel, ui->proxyIpTor);
    addSettingsField(networkForm, ui->proxyPortTorLabel, ui->proxyPortTor);
    for (auto* input : {static_cast<QLineEdit*>(ui->proxyIp), ui->proxyPort,
                       static_cast<QLineEdit*>(ui->proxyIpTor), ui->proxyPortTor}) {
        // The legacy form fixes IP and port to different widths. Let the
        // centered column give all four controls the same responsive width.
        input->setMinimumWidth(0);
        input->setMaximumWidth(QWIDGETSIZE_MAX);
        input->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        input->setAlignment(Qt::AlignHCenter);
    }

    auto* windowForm = centeredSettingsForm(ui->tabWindow);
    ui->minimizeToTray->setText(tr("Minimize to the &tray"));
    for (auto* check : {ui->hideTrayIcon, ui->minimizeToTray, ui->minimizeOnClose})
        windowForm->addWidget(check, 0, Qt::AlignHCenter);

    auto* displayForm = centeredSettingsForm(ui->tabDisplay);
    addSettingsField(displayForm, ui->langLabel, ui->lang);
    addSettingsField(displayForm, ui->unitLabel, ui->unit);
    addSettingsField(displayForm, ui->thirdPartyTxUrlsLabel, ui->thirdPartyTxUrls);
    for (auto* combo : {ui->lang, ui->unit}) {
        combo->view()->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        combo->view()->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }

    for (int i = 0; i < ui->tabWidget->count(); ++i) {
        QWidget* tab = ui->tabWidget->widget(i);
        const QString caption = ui->tabWidget->tabText(i);
        ui->tabWidget->removeTab(i);
        auto* scroller = CoinArtwork::scrollPage(tab);
        scroller->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroller->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroller->setFocusPolicy(Qt::StrongFocus);
        ui->tabWidget->insertTab(i, scroller, caption);
    }
    for (const auto key : {Qt::Key_PageUp, Qt::Key_PageDown}) {
        auto* shortcut = new QShortcut(QKeySequence(key), this);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, this, [this, key] {
            if (auto* scroller = qobject_cast<QScrollArea*>(ui->tabWidget->currentWidget()))
                scroller->verticalScrollBar()->triggerAction(key == Qt::Key_PageUp
                    ? QAbstractSlider::SliderPageStepSub : QAbstractSlider::SliderPageStepAdd);
        });
    }
    ui->tabWidget->setCurrentIndex(0);
    ui->verticalLayout->insertWidget(0, CoinArtwork::sectionNavigation(ui->tabWidget, Qt::AlignHCenter));
    ui->verticalLayout->insertWidget(1, CoinArtwork::sectionRule(this));
    ui->tabWidget->setMinimumHeight(40);
    ui->tabWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
    ui->verticalLayout->setStretchFactor(ui->tabWidget, 1);
    ui->verticalLayout->setContentsMargins(4, 0, 4, 5);
    ui->verticalLayout->setSpacing(5);

    ui->horizontalLayout_Buttons->removeWidget(ui->statusLabel);
    for (auto* spacer : {ui->horizontalSpacer_1, ui->horizontalSpacer_2}) {
        ui->horizontalLayout_Buttons->removeItem(spacer);
        delete spacer;
    }
    ui->statusLabel->setMinimumWidth(0);
    ui->statusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Maximum);
    ui->statusLabel->setAlignment(Qt::AlignCenter);
    ui->verticalLayout->insertWidget(ui->verticalLayout->count() - 1, ui->statusLabel);
    ui->okButton->setProperty("coinPrimary", true);
    ui->okButton->setText(tr("&Save"));
    ui->horizontalLayout_Buttons->setSpacing(8);
    ui->horizontalLayout_Buttons->insertStretch(0);
    ui->horizontalLayout_Buttons->addStretch();
    for (auto* button : {ui->resetButton, ui->okButton, ui->cancelButton})
        button->setMinimumHeight(30);

    /* Display elements init */
    QDir translations(":translations");
    QFont notoFont("Noto Sans Roboto", 10);
    ui->lang->setFont(notoFont);

    ui->bitcoinAtStartup->setToolTip(ui->bitcoinAtStartup->toolTip().arg(tr(PACKAGE_NAME)));
    ui->bitcoinAtStartup->setText(ui->bitcoinAtStartup->text().arg(tr(PACKAGE_NAME)));

    ui->lang->setToolTip(ui->lang->toolTip().arg(tr(PACKAGE_NAME)));
    ui->lang->addItem(QString("(") + tr("default") + QString(")"), QVariant(""));
    Q_FOREACH(const QString &langStr, translations.entryList())
    {
        QLocale locale(langStr);

        /** check if the locale name consists of 2 parts (language_country) */
        if(langStr.contains("_"))
        {
            /** display language strings as "native language - native country (locale name)", e.g. "Deutsch - Deutschland (de)" */
            ui->lang->addItem(locale.nativeLanguageName() + QString(" - ") + locale.nativeCountryName() + QString(" (") + langStr + QString(")"), QVariant(langStr));
        }
        else
        {
            /** display language strings as "native language (locale name)", e.g. "Deutsch (de)" */
            ui->lang->addItem(locale.nativeLanguageName() + QString(" (") + langStr + QString(")"), QVariant(langStr));
        }
    }
    ui->thirdPartyTxUrls->setPlaceholderText("https://example.com/tx/%s");
    ui->unit->setModel(new JotcoinUnits(this));

    /* Widget-to-option mapper */
    mapper = new QDataWidgetMapper(this);
    mapper->setSubmitPolicy(QDataWidgetMapper::ManualSubmit);
    mapper->setOrientation(Qt::Vertical);

    /* setup/change UI elements when proxy IPs are invalid/valid */
    ui->proxyIp->setCheckValidator(new ProxyAddressValidator(parent));
    ui->proxyIpTor->setCheckValidator(new ProxyAddressValidator(parent));
    connect(ui->proxyIp, SIGNAL(validationDidChange(QValidatedLineEdit *)), this, SLOT(updateProxyValidationState()));
    connect(ui->proxyIpTor, SIGNAL(validationDidChange(QValidatedLineEdit *)), this, SLOT(updateProxyValidationState()));
    connect(ui->proxyPort, SIGNAL(textChanged(const QString&)), this, SLOT(updateProxyValidationState()));
    connect(ui->proxyPortTor, SIGNAL(textChanged(const QString&)), this, SLOT(updateProxyValidationState()));
}

OptionsDialog::~OptionsDialog()
{
    delete ui;
}

void OptionsDialog::setModel(OptionsModel *_model)
{
    this->model = _model;

    if(_model)
    {
        /* check if client restart is needed and show persistent message */
        if (_model->isRestartRequired())
            showRestartWarning(true);

        QString strLabel = _model->getOverriddenByCommandLine();
        if (strLabel.isEmpty())
            strLabel = tr("none");
        ui->overriddenByCommandLineLabel->setText(strLabel);

        mapper->setModel(_model);
        setMapper();
        mapper->toFirst();

        updateDefaultProxyNets();
    }

    /* warn when one of the following settings changes by user action (placed here so init via mapper doesn't trigger them) */

    /* Main */
    connect(ui->prune, SIGNAL(clicked(bool)), this, SLOT(showRestartWarning()));
    connect(ui->prune, SIGNAL(clicked(bool)), this, SLOT(togglePruneWarning(bool)));
    connect(ui->pruneSize, SIGNAL(valueChanged(int)), this, SLOT(showRestartWarning()));
    connect(ui->databaseCache, SIGNAL(valueChanged(int)), this, SLOT(showRestartWarning()));
    connect(ui->threadsScriptVerif, SIGNAL(valueChanged(int)), this, SLOT(showRestartWarning()));
    /* Wallet */
    connect(ui->spendZeroConfChange, SIGNAL(clicked(bool)), this, SLOT(showRestartWarning()));
    /* Network */
    connect(ui->allowIncoming, SIGNAL(clicked(bool)), this, SLOT(showRestartWarning()));
    connect(ui->connectSocks, SIGNAL(clicked(bool)), this, SLOT(showRestartWarning()));
    connect(ui->connectSocksTor, SIGNAL(clicked(bool)), this, SLOT(showRestartWarning()));
    /* Display */
    connect(ui->lang, SIGNAL(valueChanged()), this, SLOT(showRestartWarning()));
    connect(ui->thirdPartyTxUrls, SIGNAL(textChanged(const QString &)), this, SLOT(showRestartWarning()));
}

void OptionsDialog::setMapper()
{
    /* Main */
    mapper->addMapping(ui->bitcoinAtStartup, OptionsModel::StartAtStartup);
    mapper->addMapping(ui->threadsScriptVerif, OptionsModel::ThreadsScriptVerif);
    mapper->addMapping(ui->databaseCache, OptionsModel::DatabaseCache);
    mapper->addMapping(ui->prune, OptionsModel::Prune);
    mapper->addMapping(ui->pruneSize, OptionsModel::PruneSize);

    /* Wallet */
    mapper->addMapping(ui->spendZeroConfChange, OptionsModel::SpendZeroConfChange);
    mapper->addMapping(ui->coinControlFeatures, OptionsModel::CoinControlFeatures);

    /* Network */
    mapper->addMapping(ui->mapPortUpnp, OptionsModel::MapPortUPnP);
    mapper->addMapping(ui->allowIncoming, OptionsModel::Listen);

    mapper->addMapping(ui->connectSocks, OptionsModel::ProxyUse);
    mapper->addMapping(ui->proxyIp, OptionsModel::ProxyIP);
    mapper->addMapping(ui->proxyPort, OptionsModel::ProxyPort);

    mapper->addMapping(ui->connectSocksTor, OptionsModel::ProxyUseTor);
    mapper->addMapping(ui->proxyIpTor, OptionsModel::ProxyIPTor);
    mapper->addMapping(ui->proxyPortTor, OptionsModel::ProxyPortTor);

    /* Window */
#ifndef Q_OS_MAC
    mapper->addMapping(ui->hideTrayIcon, OptionsModel::HideTrayIcon);
    mapper->addMapping(ui->minimizeToTray, OptionsModel::MinimizeToTray);
    mapper->addMapping(ui->minimizeOnClose, OptionsModel::MinimizeOnClose);
#endif

    /* Display */
    mapper->addMapping(ui->lang, OptionsModel::Language);
    mapper->addMapping(ui->unit, OptionsModel::DisplayUnit);
    mapper->addMapping(ui->thirdPartyTxUrls, OptionsModel::ThirdPartyTxUrls);
}

void OptionsDialog::setOkButtonState(bool fState)
{
    ui->okButton->setEnabled(fState);
}

void OptionsDialog::on_resetButton_clicked()
{
    if(model)
    {
        // confirmation dialog
        QMessageBox::StandardButton btnRetVal = CoinFace::question(this, tr("Confirm options reset"),
            tr("Client restart required to activate changes.") + "<br><br>" + tr("Client will be shut down. Do you want to proceed?"),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);

        if(btnRetVal != QMessageBox::Yes)
            return;

        /* reset all options and close GUI */
        model->Reset();
        QApplication::quit();
    }
}

void OptionsDialog::on_okButton_clicked()
{
    mapper->submit();
    accept();
    updateDefaultProxyNets();
}

void OptionsDialog::on_cancelButton_clicked()
{
    reject();
}

void OptionsDialog::on_hideTrayIcon_stateChanged(int fState)
{
    if(fState)
    {
        ui->minimizeToTray->setChecked(false);
        ui->minimizeToTray->setEnabled(false);
    }
    else
    {
        ui->minimizeToTray->setEnabled(true);
    }
}

void OptionsDialog::togglePruneWarning(bool enabled)
{
    ui->pruneWarning->setVisible(!ui->pruneWarning->isVisible());
}

void OptionsDialog::showRestartWarning(bool fPersistent)
{
    ui->statusLabel->setStyleSheet("QLabel { color: #ffab91; }");

    if(fPersistent)
    {
        ui->statusLabel->setText(tr("Client restart required to activate changes."));
    }
    else
    {
        ui->statusLabel->setText(tr("Client restart required to activate changes."));
        // clear non-persistent status label after 10 seconds
        // Todo: should perhaps be a class attribute, if we extend the use of statusLabel
        QTimer::singleShot(10000, this, SLOT(clearStatusLabel()));
    }
}

void OptionsDialog::clearStatusLabel()
{
    ui->statusLabel->clear();
    if (model && model->isRestartRequired()) {
        showRestartWarning(true);
    }
}

void OptionsDialog::updateProxyValidationState()
{
    QValidatedLineEdit *pUiProxyIp = ui->proxyIp;
    QValidatedLineEdit *otherProxyWidget = (pUiProxyIp == ui->proxyIpTor) ? ui->proxyIp : ui->proxyIpTor;
    if (pUiProxyIp->isValid() && (!ui->proxyPort->isEnabled() || ui->proxyPort->text().toInt() > 0) && (!ui->proxyPortTor->isEnabled() || ui->proxyPortTor->text().toInt() > 0))
    {
        setOkButtonState(otherProxyWidget->isValid()); //only enable ok button if both proxys are valid
        clearStatusLabel();
    }
    else
    {
        setOkButtonState(false);
        ui->statusLabel->setStyleSheet("QLabel { color: #ffab91; }");
        ui->statusLabel->setText(tr("The supplied proxy address is invalid."));
    }
}

void OptionsDialog::updateDefaultProxyNets()
{
    proxyType proxy;
    std::string strProxy;
    QString strDefaultProxyGUI;

    GetProxy(NET_IPV4, proxy);
    strProxy = proxy.proxy.ToStringIP() + ":" + proxy.proxy.ToStringPort();
    strDefaultProxyGUI = ui->proxyIp->text() + ":" + ui->proxyPort->text();
    (strProxy == strDefaultProxyGUI.toStdString()) ? ui->proxyReachIPv4->setChecked(true) : ui->proxyReachIPv4->setChecked(false);

    GetProxy(NET_IPV6, proxy);
    strProxy = proxy.proxy.ToStringIP() + ":" + proxy.proxy.ToStringPort();
    strDefaultProxyGUI = ui->proxyIp->text() + ":" + ui->proxyPort->text();
    (strProxy == strDefaultProxyGUI.toStdString()) ? ui->proxyReachIPv6->setChecked(true) : ui->proxyReachIPv6->setChecked(false);

    GetProxy(NET_TOR, proxy);
    strProxy = proxy.proxy.ToStringIP() + ":" + proxy.proxy.ToStringPort();
    strDefaultProxyGUI = ui->proxyIp->text() + ":" + ui->proxyPort->text();
    (strProxy == strDefaultProxyGUI.toStdString()) ? ui->proxyReachTor->setChecked(true) : ui->proxyReachTor->setChecked(false);
}

ProxyAddressValidator::ProxyAddressValidator(QObject *parent) :
QValidator(parent)
{
}

QValidator::State ProxyAddressValidator::validate(QString &input, int &pos) const
{
    Q_UNUSED(pos);
    // Validate the proxy
    CService serv(LookupNumeric(input.toStdString(), 9050));
    proxyType addrProxy = proxyType(serv, true);
    if (addrProxy.IsValid())
        return QValidator::Acceptable;

    return QValidator::Invalid;
}
