// Copyright (c) 2011-2016 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "receiverequestdialog.h"
#include "coinface.h"

#include <QResizeEvent>
#include "ui_receiverequestdialog.h"

#include "jotcoinunits.h"
#include "guiconstants.h"
#include "guiutil.h"
#include "optionsmodel.h"
#include "walletmodel.h"

#include <QClipboard>
#include <QDrag>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPixmap>
#include <QtMath>

#if defined(HAVE_CONFIG_H)
#include "config/bitcoin-config.h" /* for USE_QRCODE */
#endif

#ifdef USE_QRCODE
#include <qrencode.h>
#endif

QRImageWidget::QRImageWidget(QWidget *parent):
    QLabel(parent), contextMenu(0)
{
    contextMenu = new QMenu(this);
    QAction *saveImageAction = new QAction(tr("&Save Image..."), this);
    connect(saveImageAction, SIGNAL(triggered()), this, SLOT(saveImage()));
    contextMenu->addAction(saveImageAction);
    QAction *copyImageAction = new QAction(tr("&Copy Image"), this);
    connect(copyImageAction, SIGNAL(triggered()), this, SLOT(copyImage()));
    contextMenu->addAction(copyImageAction);
}

QImage QRImageWidget::exportImage()
{
    if(!pixmap())
        return QImage();
    return pixmap()->toImage();
}

void QRImageWidget::setCode(const QImage& matrix, const QString& address)
{
    code = matrix;
    if (code.isNull()) {
        clear();
        return;
    }

    const int side = qMax(1, QR_IMAGE_SIZE / code.width()) * code.width();
    const int midpoint = (address.size() + 1) / 2;
    const bool multiline = address.size() > 38;
    const QString caption = multiline
        ? address.left(midpoint) + "\n" + address.mid(midpoint) : address;
    QImage exportCode(qMax(QR_IMAGE_SIZE, side), side + (multiline ? 34 : 20), QImage::Format_RGB32);
    exportCode.fill(Qt::white);
    QPainter painter(&exportCode);
    painter.drawImage((exportCode.width() - side) / 2, 0, code.scaled(side, side));
    QFont font = GUIUtil::fixedPitchFont();
    font.setPixelSize(12);
    painter.setFont(font);
    painter.drawText(QRect(0, side, exportCode.width(), exportCode.height() - side),
        Qt::AlignTop | Qt::AlignHCenter, caption);
    painter.end();
    setPixmap(QPixmap::fromImage(exportCode));
}

void QRImageWidget::paintEvent(QPaintEvent* event)
{
    if (code.isNull()) {
        QLabel::paintEvent(event);
        return;
    }

    const qreal dpr = devicePixelRatioF();
    const QRect available = contentsRect();
    const int side = qMax(1, qFloor(qMin(available.width(), available.height()) * dpr / code.width())) * code.width();
    QPixmap display = QPixmap::fromImage(code.scaled(side, side));
    display.setDevicePixelRatio(dpr);
    QPainter painter(this);
    painter.drawPixmap(qRound((width() - side / dpr) / 2), qRound((height() - side / dpr) / 2), display);
}

void QRImageWidget::mousePressEvent(QMouseEvent *event)
{
    if(event->button() == Qt::LeftButton && pixmap())
    {
        event->accept();
        QMimeData *mimeData = new QMimeData;
        mimeData->setImageData(exportImage());

        QDrag *drag = new QDrag(this);
        drag->setMimeData(mimeData);
        drag->exec();
    } else {
        QLabel::mousePressEvent(event);
    }
}

void QRImageWidget::saveImage()
{
    if(!pixmap())
        return;
    QString fn = GUIUtil::getSaveFileName(this, tr("Save QR Code"), QString(), tr("PNG Image (*.png)"), NULL);
    if (!fn.isEmpty())
    {
        exportImage().save(fn);
    }
}

void QRImageWidget::copyImage()
{
    if(!pixmap())
        return;
    QApplication::clipboard()->setImage(exportImage());
}

void QRImageWidget::contextMenuEvent(QContextMenuEvent *event)
{
    if(!pixmap())
        return;
    contextMenu->exec(event->globalPos());
}

ReceiveRequestDialog::ReceiveRequestDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::ReceiveRequestDialog),
    model(0)
{
    ui->setupUi(this);
    ui->lblQRCode->setMinimumSize(0, 0);
    ui->lblQRCode->setFixedSize(128, 128);
    ui->lblQRCode->setAlignment(Qt::AlignCenter);
    ui->lblQRCode->setWordWrap(true);
    ui->verticalLayout_3->setContentsMargins(0, 0, 0, 0);
    ui->verticalLayout_3->setSpacing(6);
    ui->verticalLayout_3->setAlignment(ui->lblQRCode, Qt::AlignHCenter);
    ui->verticalLayout_3->insertWidget(ui->verticalLayout_3->indexOf(ui->outUri), CoinArtwork::sectionRule(this));
    CoinArtwork::integrateViewport(ui->outUri);
    ui->outUri->setMinimumHeight(64);
    ui->outUri->setMaximumHeight(94);
    ui->outUri->setAccessibleName(tr("Receiving address and payment details"));
    ui->outUri->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->btnSaveAs->setText(tr("&Save QR"));
    ui->outUri->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    ui->outUri->document()->setDocumentMargin(2);
    ui->outUri->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    ui->btnCopyAddress->setProperty("coinPrimary", true);
    ui->horizontalLayout->removeWidget(ui->buttonBox);
    ui->verticalLayout_3->addWidget(ui->buttonBox, 0, Qt::AlignHCenter);
    ui->horizontalLayout->setSpacing(7);
    ui->buttonBox->setCenterButtons(true);
    for (auto* button : {ui->btnCopyURI, ui->btnCopyAddress, ui->btnSaveAs})
        button->setMinimumHeight(30);
    ui->horizontalLayout->setAlignment(Qt::AlignHCenter);


#ifndef USE_QRCODE
    ui->btnSaveAs->setVisible(false);
    ui->lblQRCode->setVisible(false);
#endif

    connect(ui->btnSaveAs, SIGNAL(clicked()), ui->lblQRCode, SLOT(saveImage()));
}

ReceiveRequestDialog::~ReceiveRequestDialog()
{
    delete ui;
}

void ReceiveRequestDialog::resizeEvent(QResizeEvent* event)
{
    QDialog::resizeEvent(event);
    int rowWidth = 0;
    for (auto* button : {ui->btnCopyURI, ui->btnCopyAddress, ui->btnSaveAs}) {
        if (!button->isHidden())
            rowWidth += button->sizeHint().width() + ui->horizontalLayout->spacing();
    }
    const auto direction = rowWidth > contentsRect().width()
        ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    if (direction != ui->horizontalLayout->direction())
        ui->horizontalLayout->setDirection(direction);
}

void ReceiveRequestDialog::setModel(OptionsModel *_model)
{
    this->model = _model;

    if (_model)
        connect(_model, SIGNAL(displayUnitChanged(int)), this, SLOT(update()));

    // update the display unit if necessary
    update();
}

void ReceiveRequestDialog::setInfo(const SendCoinsRecipient &_info)
{
    this->info = _info;
    update();
}

void ReceiveRequestDialog::update()
{
    if(!model)
        return;
    setWindowTitle(tr("Payment request"));

    QString uri = GUIUtil::formatJotcoinURI(info);
    ui->btnSaveAs->setEnabled(false);
    QString html = "<html><div align='center'>";
    html += "<b>" + tr("Address") + "</b><br><tt>" + GUIUtil::HtmlEscape(info.address) + "</tt><br>";
    if(info.amount)
        html += "<b>"+tr("Amount")+"</b>: " + JotcoinUnits::formatHtmlWithUnit(model->getDisplayUnit(), info.amount) + "<br>";
    if(!info.label.isEmpty())
        html += "<b>"+tr("Label")+"</b>: " + GUIUtil::HtmlEscape(info.label) + "<br>";
    if(!info.message.isEmpty())
        html += "<b>"+tr("Message")+"</b>: " + GUIUtil::HtmlEscape(info.message) + "<br>";
    ui->outUri->setHtml(html + "</div></html>");

#ifdef USE_QRCODE
    ui->lblQRCode->setCode(QImage(), QString());
    if(!uri.isEmpty())
    {
        // limit URI length
        if (uri.length() > MAX_URI_LENGTH)
        {
            ui->lblQRCode->setText(tr("Resulting URI too long, try to reduce the text for label / message."));
        } else {
            QRcode *code = QRcode_encodeString(uri.toUtf8().constData(), 0, QR_ECLEVEL_L, QR_MODE_8, 1);
            if (!code)
            {
                ui->lblQRCode->setText(tr("Error encoding URI into QR Code."));
                return;
            }
            QImage qrImage = QImage(code->width + 8, code->width + 8, QImage::Format_RGB32);
            qrImage.fill(0xffffff);
            unsigned char *p = code->data;
            for (int y = 0; y < code->width; y++)
            {
                for (int x = 0; x < code->width; x++)
                {
                    qrImage.setPixel(x + 4, y + 4, ((*p & 1) ? 0x0 : 0xffffff));
                    p++;
                }
            }
            QRcode_free(code);

            ui->lblQRCode->setCode(qrImage, info.address);
            ui->btnSaveAs->setEnabled(true);
        }
    }
#endif
}

void ReceiveRequestDialog::on_btnCopyURI_clicked()
{
    GUIUtil::setClipboard(GUIUtil::formatJotcoinURI(info));
}

void ReceiveRequestDialog::on_btnCopyAddress_clicked()
{
    GUIUtil::setClipboard(info.address);
}
