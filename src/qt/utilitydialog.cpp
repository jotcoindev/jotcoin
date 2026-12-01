// Copyright (c) 2011-2016 The Bitcoin Core developers
// Copyright (c) 2021-2023 The Soqucoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#if defined(HAVE_CONFIG_H)
#include "config/bitcoin-config.h"
#endif

#include "utilitydialog.h"
#include "coinface.h"

#include "ui_helpmessagedialog.h"
#include "ui_paperwalletdialog.h"

#include "jotcoinunits.h"

#ifdef ENABLE_WALLET
#include "sendcoinsdialog.h"
#include "sendcoinsentry.h"
#include "coincontroldialog.h"
#endif

#include "optionsmodel.h"
#include "jotcoingui.h"
#include "clientmodel.h"
#include "guiconstants.h"
#include "intro.h"
#include "guiutil.h"

#include "base58.h"
#include "chainparams.h"
#include "clientversion.h"
#include "init.h"
#include "key.h"
#include "util.h"
#include "net.h"
#include "random.h"
#include "support/cleanse.h"
#include "utiladdress.h"
#include "utilstrencodings.h"

#include <memory>
#include <stdio.h>

#include <QCloseEvent>
#include <QFont>
#include <QLabel>
#include <QRegExp>
#include <QTextTable>
#include <QTextCursor>
#include <QVBoxLayout>
#include <QInputDialog>
#include <QLineEdit>

#ifdef USE_QRCODE
#include <qrencode.h>
#endif

#include <QtPrintSupport/QPrinter>
#include <QtPrintSupport/QPrintDialog>
#include <QtPrintSupport/QPrintPreviewDialog>
#include <QtPrintSupport/QPrinterInfo>
#include <QPainter>
#include <QGuiApplication>
#include <QScreen>
#include <QWindow>
#include "walletmodel.h"

/** "Help message" or "About" dialog box */
HelpMessageDialog::HelpMessageDialog(QWidget *parent, bool about) :
    QDialog(parent),
    ui(new Ui::HelpMessageDialog)
{
    ui->setupUi(this);

    const QString version = QString::fromStdString(FormatProductVersion());

    if (about)
    {
        setWindowTitle(tr("About %1").arg(tr(PACKAGE_NAME)));
        resize(655, 365);
        ui->aboutLogo->setFixedSize(72, 72);
        ui->aboutLogo->setScaledContents(false);
        ui->aboutLogo->setAlignment(Qt::AlignCenter);
        ui->aboutLogo->setPixmap(QIcon(QStringLiteral(":/icons/jotcoin")).pixmap(QSize(72, 72)));

        /// HTML-format the license message from the core
        QString licenseInfo = QString::fromStdString(LicenseInfo());
        QString licenseInfoHTML = licenseInfo;
        // Make URLs clickable
        QRegExp uri("<(.*)>", Qt::CaseSensitive, QRegExp::RegExp2);
        uri.setMinimal(true); // use non-greedy matching
        licenseInfoHTML.replace(uri, "<a href=\"\\1\">\\1</a>");
        // Replace newlines with HTML breaks
        licenseInfoHTML.replace("\n", "<br>");

        ui->aboutMessage->setTextFormat(Qt::RichText);
        ui->scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        ui->scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        const QString credit = tr("Developed by Jotcoin Developers");
        const QString description = tr("Jotcoin is an independent Scrypt Proof-of-Work cryptocurrency "
                                       "supporting AuxPoW merged mining and post-quantum ML-DSA-44 signatures.");
        text = version + "\n" + credit + "\n\n" + description + "\n\n" + licenseInfo;
        ui->aboutMessage->setText("<b>" + version.toHtmlEscaped() + "</b><br>" + credit.toHtmlEscaped() +
                                  "<br><br>" + description.toHtmlEscaped() + "<br><br>" + licenseInfoHTML);
        ui->aboutMessage->setWordWrap(true);
        ui->helpMessage->setVisible(false);
    } else {
        setWindowTitle(tr("Command-line options"));
        QString header = tr("Usage:") + "\n" +
            "  jotcoin-qt [" + tr("command-line options") + "]                     " + "\n";
        QTextCursor cursor(ui->helpMessage->document());
        cursor.insertText(version);
        cursor.insertBlock();
        cursor.insertText(header);
        cursor.insertBlock();

        std::string strUsage = HelpMessage(HMM_BITCOIN_QT);
        const bool showDebug = GetBoolArg("-help-debug", false);
        strUsage += HelpMessageGroup(tr("UI Options:").toStdString());
        strUsage += HelpMessageOpt("-choosedatadir", strprintf(tr("Choose data directory on startup (default: %u)").toStdString(), DEFAULT_CHOOSE_DATADIR));
        strUsage += HelpMessageOpt("-lang=<lang>", tr("Set language, for example \"de_DE\" (default: system locale)").toStdString());
        strUsage += HelpMessageOpt("-min", tr("Start minimized").toStdString());
        strUsage += HelpMessageOpt("-splash", strprintf(tr("Show splash screen on startup (default: %u)").toStdString(), DEFAULT_SPLASHSCREEN));
        strUsage += HelpMessageOpt("-resetguisettings", tr("Reset all settings changed in the GUI").toStdString());
        if (showDebug) {
            strUsage += HelpMessageOpt("-uiplatform", strprintf("Select platform to customize UI for (one of windows, macosx, other; default: %s)", JotcoinGUI::DEFAULT_UIPLATFORM));
        }
        QString coreOptions = QString::fromStdString(strUsage);
        text = version + "\n" + header + "\n" + coreOptions;

        QTextTableFormat tf;
        tf.setBorderStyle(QTextFrameFormat::BorderStyle_None);
        tf.setCellPadding(2);
        QVector<QTextLength> widths;
        widths << QTextLength(QTextLength::PercentageLength, 35);
        widths << QTextLength(QTextLength::PercentageLength, 65);
        tf.setColumnWidthConstraints(widths);

        QTextCharFormat bold;
        bold.setFontWeight(QFont::Bold);

        Q_FOREACH (const QString &line, coreOptions.split("\n")) {
            if (line.startsWith("  -"))
            {
                cursor.currentTable()->appendRows(1);
                cursor.movePosition(QTextCursor::PreviousCell);
                cursor.movePosition(QTextCursor::NextRow);
                cursor.insertText(line.trimmed());
                cursor.movePosition(QTextCursor::NextCell);
            } else if (line.startsWith("   ")) {
                cursor.insertText(line.trimmed()+' ');
            } else if (line.size() > 0) {
                //Title of a group
                if (cursor.currentTable())
                    cursor.currentTable()->appendRows(1);
                cursor.movePosition(QTextCursor::Down);
                cursor.insertText(line.trimmed(), bold);
                cursor.insertTable(1, 2, tf);
            }
        }

        ui->helpMessage->moveCursor(QTextCursor::Start);
        ui->scrollArea->setVisible(false);
        ui->aboutLogo->setVisible(false);
    }
}

HelpMessageDialog::~HelpMessageDialog()
{
    delete ui;
}

void HelpMessageDialog::printToConsole()
{
    // On other operating systems, the expected action is to print the message to the console.
    fprintf(stdout, "%s\n", qPrintable(text));
}

void HelpMessageDialog::showOrPrint()
{
#if defined(WIN32)
    // On Windows, show a message box, as there is no stderr/stdout in windowed applications
    CoinFace::execDialog(*this);
#else
    // On other operating systems, print help text to console
    printToConsole();
#endif
}

void HelpMessageDialog::on_okButton_accepted()
{
    close();
}

/** "PaperWallet" dialog box */
PaperWalletDialog::PaperWalletDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::PaperWalletDialog)
{
    ui->setupUi(this);

    ui->buttonBox->addButton(tr("Close"), QDialogButtonBox::RejectRole);

    // Begin with a small bold monospace font for the textual version of the key and address.
    QFont font("Courier");
    font.setBold(true);
    font.setStyleHint(QFont::TypeWriter);
    font.setPixelSize(1);
    ui->addressText->setFont(font);
    ui->privateKeyText->setFont(font);
    ui->addressText->setAlignment(Qt::AlignJustify);
    ui->privateKeyText->setAlignment(Qt::AlignJustify);
    setFixedSize(size());
}

void PaperWalletDialog::setClientModel(ClientModel *_clientModel)
{
    this->clientModel = _clientModel;

    // FIXME: This cannot be the right way of doing something on open
    if (_clientModel && _clientModel->getNetworkActive()) {
        CoinFace::critical(this, tr("Warning: Network Activity Detected"), tr("It is recommended to disconnect from the internet before printing paper wallets. Even though paper wallets are generated on your local computer, it is still possible to unknowingly have malware that transmits your screen to a remote location. It is also recommended to print to a local printer vs a network printer since that network traffic can be monitored. Some advanced printers also store copies of each printed document. Proceed with caution relative to the amount of value you plan to store on each address."), QMessageBox::Ok, QMessageBox::Ok);
    }
}

void PaperWalletDialog::setModel(WalletModel *model)
{
    RandAddSeed();
    this->model = model;
    this->on_getNewAddress_clicked();
}

PaperWalletDialog::~PaperWalletDialog()
{
    delete ui;
}

void PaperWalletDialog::on_getNewAddress_clicked()
{
    // Use the wallet's existing seed WIF format so both codes fit on paper.
    class PaperSecret : public CBase58Data
    {
    public:
        explicit PaperSecret(const unsigned char* seed)
        {
            SetData(Params().Base58Prefix(CChainParams::SECRET_KEY), seed, CKey::SEED_SIZE + 1);
        }
    };
    CKey key;
    unsigned char seed[CKey::SEED_SIZE + 1];
    do {
        GetStrongRandBytes(seed, CKey::SEED_SIZE);
    } while (!key.SetSeed(seed));
    seed[CKey::SEED_SIZE] = 0x02;
    const PaperSecret secret(seed);
    memory_cleanse(seed, sizeof(seed));

    const CPubKey pubkey = key.GetPubKey();
    const std::string myPrivKey = secret.ToString();
    const std::string myPubKey = HexStr(pubkey.begin(), pubkey.end());
    const std::string myAddress = EncodeDilithiumAddress(pubkey, Params().Bech32HRP());

#ifdef USE_QRCODE
    const auto setCode = [this](QLabel* label, const std::string& value) {
        QRcode* code = QRcode_encodeString(value.c_str(), 0, QR_ECLEVEL_M, QR_MODE_8, 1);
        if (!code) {
            label->setText(tr("QR encoding failed"));
            return;
        }
        const int margin = 4;
        const int side = code->width + 2 * margin;
        const int scale = qMax(1, label->width() / side);
        QImage image(label->size(), QImage::Format_RGB32);
        image.fill(Qt::white);
        const int offset = (image.width() - side * scale) / 2 + margin * scale;
        QPainter painter(&image);
        for (int y = 0; y < code->width; ++y) {
            for (int x = 0; x < code->width; ++x) {
                if (code->data[y * code->width + x] & 1)
                    painter.fillRect(offset + x * scale, offset + y * scale, scale, scale, Qt::black);
            }
        }
        painter.end();
        QRcode_free(code);
        label->setPixmap(QPixmap::fromImage(image));
    };
    setCode(ui->addressQRCode, myAddress);
    setCode(ui->privateKeyQRCode, myPrivKey);
#endif

    // Populate the Texts
    ui->addressText->setText(myAddress.c_str());
    ui->privateKeyText->setText(QString::fromStdString(myPrivKey));

    ui->publicKey->setHtml(myPubKey.c_str());

    // Update the fonts to fit the height of the wallet.
    // This should only really trigger the first time since the font size persists.
    double paperHeight = (double)ui->paperTemplate->height();
    double maxTextWidth = paperHeight * 0.98;
    double minTextWidth = paperHeight * 0.95;
    int pixelSizeStep = 1;

    int addressTextLength = ui->addressText->fontMetrics().boundingRect(ui->addressText->text()).width();
    QFont font = ui->addressText->font();
    for (int i = 0; i < PAPER_WALLET_READJUST_LIMIT; i++) {
        if (addressTextLength < minTextWidth) {
            font.setPixelSize(font.pixelSize() + pixelSizeStep);
            ui->addressText->setFont(font);
            addressTextLength = ui->addressText->fontMetrics().boundingRect(ui->addressText->text()).width();
        } else {
            break;
        }
    }
    if (addressTextLength > maxTextWidth) {
        font.setPixelSize(font.pixelSize() - pixelSizeStep);
        ui->addressText->setFont(font);
        addressTextLength = ui->addressText->fontMetrics().boundingRect(ui->addressText->text()).width();
    }

    int privateKeyTextLength = ui->privateKeyText->fontMetrics().boundingRect(ui->privateKeyText->text()).width();
    font = ui->privateKeyText->font();
    for (int i = 0; i < PAPER_WALLET_READJUST_LIMIT; i++) {
        if (privateKeyTextLength < minTextWidth) {
            font.setPixelSize(font.pixelSize() + pixelSizeStep);
            ui->privateKeyText->setFont(font);
            privateKeyTextLength = ui->privateKeyText->fontMetrics().boundingRect(ui->privateKeyText->text()).width();
        } else {
            break;
        }
    }
    if (privateKeyTextLength > maxTextWidth) {
        font.setPixelSize(font.pixelSize() - pixelSizeStep);
        ui->privateKeyText->setFont(font);
        privateKeyTextLength = ui->privateKeyText->fontMetrics().boundingRect(ui->privateKeyText->text()).width();
    }
}

void PaperWalletDialog::on_printButton_clicked()
{
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog qpd(&printer, this);

    QPrinterInfo printerinfo(printer);
    QPageSize papersize = printerinfo.defaultPageSize();

    qpd.setPrintRange(QAbstractPrintDialog::AllPages);
    QList<QString> recipientPubKeyHashes;

    if (qpd.exec() != QDialog::Accepted) {
        return;
    }

    printer.setOrientation(QPrinter::Portrait);
    printer.QPagedPaintDevice::setPageSize(papersize);
    printer.setFullPage(true);

    QPainter painter;
    if (!painter.begin(&printer)) { // failed to open file
        CoinFace::critical(this, tr("Printing Error"), tr("failed to open file, is it writable?"), QMessageBox::Ok, QMessageBox::Ok);
        return;
    }

    int walletCount = ui->walletCount->currentIndex() + 1;
    int walletsPerPage = 4;

    int pageHeight = printer.pageRect().height() - PAPER_WALLET_PAGE_MARGIN;
    int walletHeight = ui->paperTemplate->height();
    double computedWalletHeight = 0.9 * pageHeight / walletsPerPage;
    double scale = computedWalletHeight / walletHeight;
    double walletPadding = pageHeight * 0.05 / (walletsPerPage - 1) / scale;

    QRegion walletRegion = QRegion(ui->paperTemplate->x(), ui->paperTemplate->y(), ui->paperTemplate->width(), ui->paperTemplate->height());
    painter.scale(scale, scale);

    for (int i = 0; i < walletCount; i++) {
        QPoint point = QPoint(PAPER_WALLET_PAGE_MARGIN, (PAPER_WALLET_PAGE_MARGIN / 2) + (i % walletsPerPage) * (walletHeight + walletPadding));
        this->render(&painter, point, walletRegion);
        recipientPubKeyHashes.append(ui->addressText->text());

        if (i % walletsPerPage == (walletsPerPage - 1)) {
            printer.newPage();
        }

        this->on_getNewAddress_clicked();
    }

    painter.end();

#ifdef ENABLE_WALLET
    QStringList formatted;

    std::unique_ptr<WalletModelTransaction> tx;
    const int unit = model->getOptionsModel()->getDisplayUnit();
    std::unique_ptr<WalletModel::UnlockContext> unlock;
    while (true) {
        QInputDialog amountDialog(this);
        amountDialog.setWindowTitle(tr("Fund paper wallets"));
        amountDialog.setLabelText(tr("Verify the printed wallets, then enter the amount in %1 to send to each wallet.")
            .arg(JotcoinUnits::name(unit)));
        if (CoinFace::execDialog(amountDialog) != QDialog::Accepted)
            return;
        const QString entered = amountDialog.textValue();

        CAmount amount = 0;
        if (!JotcoinUnits::parse(unit, entered, &amount) || amount <= 0 ||
            amount > MAX_MONEY / qMax(1, recipientPubKeyHashes.size())) {
            CoinFace::warning(this, tr("Fund paper wallets"), tr("Enter a valid positive amount."));
            continue;
        }

        if (!unlock)
            unlock.reset(new WalletModel::UnlockContext(model->requestUnlock()));
        if (!unlock->isValid())
            return;

        QList<SendCoinsRecipient> recipients;
        formatted.clear();
        for (const QString& dest : recipientPubKeyHashes) {
            recipients.append(SendCoinsRecipient(dest, tr("Paper wallet %1").arg(dest), amount, ""));
            formatted.append(tr("<b>%1</b> to paper wallet <span style='font-family: monospace;'>%2</span>")
                .arg(JotcoinUnits::formatWithUnit(unit, amount), GUIUtil::HtmlEscape(dest)));
        }

        tx.reset(new WalletModelTransaction(recipients));

        WalletModel::SendCoinsReturn prepareStatus;
        if (this->model->getOptionsModel()->getCoinControlFeatures()) // coin control enabled
            prepareStatus = this->model->prepareTransaction(*tx, CoinControlDialog::coinControl);
        else
            prepareStatus = this->model->prepareTransaction(*tx);

        if (prepareStatus.status == WalletModel::InvalidAddress) {
            CoinFace::critical(this, tr("Send Coins"), tr("The recipient address is not valid, please recheck."), QMessageBox::Ok, QMessageBox::Ok);
        } else if (prepareStatus.status == WalletModel::InvalidAmount) {
            CoinFace::critical(this, tr("Send Coins"), tr("The amount to pay must be larger than 0"), QMessageBox::Ok, QMessageBox::Ok);
        } else if (prepareStatus.status == WalletModel::AmountExceedsBalance) {
            CoinFace::critical(this, tr("Send Coins"), tr("The amount exceeds your balance."), QMessageBox::Ok, QMessageBox::Ok);
        } else if (prepareStatus.status == WalletModel::AmountWithFeeExceedsBalance) {
            CoinFace::critical(this, tr("Send Coins"), tr("The total exceeds your balance when the transaction fee is included"), QMessageBox::Ok, QMessageBox::Ok);
        } else if (prepareStatus.status == WalletModel::DuplicateAddress) {
            CoinFace::critical(this, tr("Send Coins"), tr("Duplicate address found, can only send to each address once per send operation."), QMessageBox::Ok, QMessageBox::Ok);
        } else if (prepareStatus.status == WalletModel::TransactionCreationFailed) {
            CoinFace::critical(this, tr("Send Coins"), tr("Transaction creation failed!"), QMessageBox::Ok, QMessageBox::Ok);
        } else if (prepareStatus.status == WalletModel::OK) {
            break;
        } else {
            return;
        }
    }

    // Stolen from sendcoinsdialog.cpp
    qint64 txFee = tx->getTransactionFee();
    QString questionString = tr("Are you sure you want to send?");
    questionString.append("<br /><br />%1");

    if (txFee > 0) {
        // append fee string if a fee is required
        questionString.append("<hr /><span style='color:#aa0000;'>");
        questionString.append(JotcoinUnits::formatWithUnit(model->getOptionsModel()->getDisplayUnit(), txFee));
        questionString.append("</span> ");
        questionString.append(tx->requiresBulkFee()
            ? tr("bulk transaction fee. Confirm to approve this fee and sign the transaction.")
            : tr("added as transaction fee"));
    }

    // add total amount in all subdivision units
    questionString.append("<hr />");
    qint64 totalAmount = tx->getTotalTransactionAmount() + txFee;
    QStringList alternativeUnits;
    Q_FOREACH (JotcoinUnits::Unit u, JotcoinUnits::availableUnits()) {
        if (u != model->getOptionsModel()->getDisplayUnit())
            alternativeUnits.append(JotcoinUnits::formatWithUnit(u, totalAmount));
    }

    questionString.append(tr("Total Amount %1 (= %2)")
                              .arg(JotcoinUnits::formatWithUnit(model->getOptionsModel()->getDisplayUnit(), totalAmount))
                              .arg(alternativeUnits.join(" " + tr("or") + " ")));

    QMessageBox::StandardButton retval = CoinFace::question(this, tr("Confirm send coins"), questionString.arg(formatted.join("<br />")), QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);

    if (retval != QMessageBox::Yes) {
        return;
    }

    WalletModel::SendCoinsReturn sendStatus = this->model->sendCoins(*tx);

    if (sendStatus.status == WalletModel::TransactionCommitFailed) {
        CoinFace::critical(this, tr("Send Coins"), tr("The transaction was rejected! This might happen if some of the coins in your wallet were already spent, such as if you used a copy of wallet.dat and coins were spent in the copy but not marked as spent here."), QMessageBox::Ok, QMessageBox::Ok);
    }
#endif
    return;
}

/** "Shutdown" window */
ShutdownWindow::ShutdownWindow()
    : QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint)
{
    setWindowTitle(tr("Jotcoin Core is shutting down..."));
    setAccessibleDescription(tr("Please do not shut down your computer until this window disappears."));
    setWindowIcon(QIcon(QStringLiteral(":/icons/jotcoin")));
}

void ShutdownWindow::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    CoinArtwork::paintFace(painter, rect());

    const int diameter = width();
    const int logoSize = diameter / 4;
    QIcon(QStringLiteral(":/icons/jotcoin")).paint(&painter,
        QRect((diameter - logoSize) / 2, diameter * 17 / 100, logoSize, logoSize));
    QFont font = painter.font();
    font.setWeight(QFont::DemiBold);
    font.setPixelSize(qBound(11, diameter / 24, 22));
    painter.setFont(font);
    painter.setPen(QColor("#ffe5c5"));
    painter.drawText(QRect(diameter / 6, diameter * 43 / 100, diameter * 2 / 3, diameter * 15 / 100),
        Qt::AlignCenter | Qt::TextWordWrap, windowTitle());

    font.setWeight(QFont::Normal);
    font.setPixelSize(qBound(10, diameter / 32, 16));
    painter.setFont(font);
    painter.setPen(QColor("#efd6b9"));
    painter.drawText(QRect(diameter / 5, diameter * 59 / 100, diameter * 3 / 5, diameter / 6),
        Qt::AlignCenter | Qt::TextWordWrap,
        accessibleDescription());
}

QWidget* ShutdownWindow::showShutdownWindow(JotcoinGUI* window)
{
    if (!window)
        return nullptr;

    auto* shutdownWindow = new ShutdownWindow;
    const QScreen* screen = window->windowHandle() ? window->windowHandle()->screen()
                                                    : QGuiApplication::primaryScreen();
    const QRect area = screen->availableGeometry();
    const int diameter = qMin(480, CoinArtwork::screenDiameter(*screen));
    CoinArtwork::configureWindow(*shutdownWindow, diameter);
    const QPoint center = window->isVisible() && !window->isMinimized()
        ? window->geometry().center() : area.center();
    shutdownWindow->move(
        qBound(area.left(), center.x() - diameter / 2, area.right() - diameter + 1),
        qBound(area.top(), center.y() - diameter / 2, area.bottom() - diameter + 1));
    shutdownWindow->show();
    return shutdownWindow;
}

void ShutdownWindow::closeEvent(QCloseEvent *event)
{
    event->ignore();
}
