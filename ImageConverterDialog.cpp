#include "ImageConverterDialog.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

#include "MediaDetector.h"

ImageConverterDialog::ImageConverterDialog(const QString &initialSourceDir,
                                           const QString &initialTargetDir,
                                           QWidget *parent)
    : QDialog(parent), m_isRunning(false), m_cancelRequested(false)
{
    setWindowTitle(tr("Grafikkonvertierung"));
    resize(920, 620);

    setupUi();

    if (!initialSourceDir.isEmpty() && QDir(initialSourceDir).exists())
    {
        m_sourceDirEdit->setText(initialSourceDir);
    }
    else
    {
        m_sourceDirEdit->setText(QDir::homePath());
    }

    if (!initialTargetDir.isEmpty() && QDir(initialTargetDir).exists())
    {
        m_targetDirEdit->setText(initialTargetDir);
    }
    else
    {
        m_targetDirEdit->setText(m_sourceDirEdit->text());
    }

    onRefreshList();
}

void ImageConverterDialog::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(8);

    // 1. Quellverzeichnis + Buttons
    QHBoxLayout *srcLayout = new QHBoxLayout();
    srcLayout->addWidget(new QLabel(tr("Quellverzeichnis:"), this));
    m_sourceDirEdit = new QLineEdit(this);
    m_browseSourceBtn = new QPushButton(tr("Browse..."), this);
    m_rescanBtn = new QPushButton(tr("Neu einlesen"), this);
    srcLayout->addWidget(m_sourceDirEdit, 1);
    srcLayout->addWidget(m_browseSourceBtn);
    srcLayout->addWidget(m_rescanBtn);
    mainLayout->addLayout(srcLayout);

    // 2. Zielverzeichnis + Button
    QHBoxLayout *dstLayout = new QHBoxLayout();
    dstLayout->addWidget(new QLabel(tr("Zielverzeichnis:"), this));
    m_targetDirEdit = new QLineEdit(this);
    m_browseTargetBtn = new QPushButton(tr("Browse..."), this);
    dstLayout->addWidget(m_targetDirEdit, 1);
    dstLayout->addWidget(m_browseTargetBtn);
    mainLayout->addLayout(dstLayout);

    // 3. Dateimaske + Auswahlbuttons + Vorschau-Checkbox

    // 3. Dateimaske + Auswahlbuttons
    QHBoxLayout *filterLayout = new QHBoxLayout();
    filterLayout->addWidget(new QLabel(tr("File mask:"), this));
    m_maskEdit = new QLineEdit(this);
    m_maskEdit->setText("*.bmp *.jpg *.jpeg *.png *.gif *.tif *.tiff");
    m_maskEdit->setMaximumWidth(280);

    m_selectAllBtn = new QPushButton(tr("Select All"), this);
    m_selectNoneBtn = new QPushButton(tr("Select None"), this);

    filterLayout->addWidget(m_maskEdit);
    filterLayout->addSpacing(8);
    filterLayout->addWidget(m_selectAllBtn);
    filterLayout->addWidget(m_selectNoneBtn);
    filterLayout->addStretch(1);
    mainLayout->addLayout(filterLayout);

    // 4. Hauptbereich: Dateiliste links, Bildvorschau mit CheckBox rechts
    QHBoxLayout *centerLayout = new QHBoxLayout();
    centerLayout->setSpacing(10);

    m_fileList = new QListWidget(this);
    m_fileList->setSelectionMode(QAbstractItemView::SingleSelection);
    centerLayout->addWidget(m_fileList, 3);

    QWidget *previewContainer = new QWidget(this);
    QVBoxLayout *previewLayout = new QVBoxLayout(previewContainer);
    previewLayout->setContentsMargins(0, 0, 0, 0);
    previewLayout->setSpacing(4);

    m_previewCheckBox = new QCheckBox(tr("Vorschau"), previewContainer);
    m_previewCheckBox->setChecked(true);

    m_previewImageLabel = new QLabel(tr("Keine Vorschau"), previewContainer);
    m_previewImageLabel->setAlignment(Qt::AlignCenter);
    m_previewImageLabel->setMinimumSize(280, 240);
    m_previewImageLabel->setStyleSheet("border: 1px solid #888888; background-color: #1e1e1e; color: #cccccc;");

    m_previewInfoLabel = new QLabel(previewContainer);
    m_previewInfoLabel->setAlignment(Qt::AlignCenter);

    previewLayout->addWidget(m_previewCheckBox);
    previewLayout->addWidget(m_previewImageLabel, 1);
    previewLayout->addWidget(m_previewInfoLabel);
    centerLayout->addWidget(previewContainer, 2);

    mainLayout->addLayout(centerLayout, 1);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setObjectName("converterProgressBar");

    auto updateConverterProgressStyle = [this](int val)
    {
        bool overText = (val >= 48);
        QString textColor = overText ? "#ffffff" : "#000000";

        m_progressBar->setStyleSheet(QString(
                                         "QProgressBar#converterProgressBar {"
                                         "  border: 1px solid #888888;"
                                         "  border-radius: 3px;"
                                         "  text-align: center;"
                                         "  font-weight: bold;"
                                         "  color: %1;"
                                         "  background-color: #e6e6e6;"
                                         "}"
                                         "QProgressBar#converterProgressBar::chunk {"
                                         "  background-color: #2b7de9;"
                                         "  border-radius: 2px;"
                                         "}")
                                         .arg(textColor));

        QPalette pal = m_progressBar->palette();
        pal.setColor(QPalette::Text, overText ? Qt::white : Qt::black);
        pal.setColor(QPalette::HighlightedText, Qt::white);
        m_progressBar->setPalette(pal);
    };

    connect(m_progressBar, &QProgressBar::valueChanged, this, updateConverterProgressStyle);
    updateConverterProgressStyle(0);
    mainLayout->addWidget(m_progressBar);

    // 5. Optionen: Zielformat + Verhalten bei vorhandenen Dateien
    QHBoxLayout *optionsLayout = new QHBoxLayout();

    QGroupBox *formatGroup = new QGroupBox(tr("Zielformat:"), this);
    QHBoxLayout *formatLayout = new QHBoxLayout(formatGroup);
    m_targetFormatCombo = new QComboBox(formatGroup);
    m_targetFormatCombo->addItems({"PNG", "JPG", "WEBP", "BMP", "TIFF"});
    formatLayout->addWidget(m_targetFormatCombo);
    optionsLayout->addWidget(formatGroup);

    QGroupBox *conflictGroup = new QGroupBox(tr("Dateioptionen"), this);
    QHBoxLayout *conflictLayout = new QHBoxLayout(conflictGroup);
    m_overwriteRadio = new QRadioButton(tr("Dateien ueberschreiben"), conflictGroup);
    m_renameRadio = new QRadioButton(tr("Dateien umbenennen"), conflictGroup);
    m_overwriteRadio->setChecked(true);

    QButtonGroup *conflictBtnGroup = new QButtonGroup(this);
    conflictBtnGroup->addButton(m_overwriteRadio);
    conflictBtnGroup->addButton(m_renameRadio);

    conflictLayout->addWidget(m_overwriteRadio);
    conflictLayout->addWidget(m_renameRadio);
    optionsLayout->addWidget(conflictGroup, 1);

    mainLayout->addLayout(optionsLayout);

    // 6. Statuszeile + Aktionsbuttons
    QHBoxLayout *bottomLayout = new QHBoxLayout();
    m_statusLabel = new QLabel(tr("Bereit"), this);
    m_startBtn = new QPushButton(tr("Konvertieren starten"), this);
    m_closeBtn = new QPushButton(tr("Close"), this);

    bottomLayout->addWidget(m_statusLabel, 1);
    bottomLayout->addWidget(m_startBtn);
    bottomLayout->addWidget(m_closeBtn);
    mainLayout->addLayout(bottomLayout);

    // Verbindungen
    connect(m_browseSourceBtn, &QPushButton::clicked, this, &ImageConverterDialog::onBrowseSource);
    connect(m_browseTargetBtn, &QPushButton::clicked, this, &ImageConverterDialog::onBrowseTarget);
    connect(m_rescanBtn, &QPushButton::clicked, this, &ImageConverterDialog::onRefreshList);
    connect(m_maskEdit, &QLineEdit::returnPressed, this, &ImageConverterDialog::onRefreshList);
    connect(m_selectAllBtn, &QPushButton::clicked, this, &ImageConverterDialog::onSelectAll);
    connect(m_selectNoneBtn, &QPushButton::clicked, this, &ImageConverterDialog::onSelectNone);
    connect(m_previewCheckBox, &QCheckBox::toggled, this, &ImageConverterDialog::onPreviewToggled);
    connect(m_fileList, &QListWidget::currentItemChanged, this, &ImageConverterDialog::onCurrentItemChanged);
    connect(m_startBtn, &QPushButton::clicked, this, &ImageConverterDialog::onStartConversion);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::reject);
}

QStringList ImageConverterDialog::parseMaskFilters() const
{
    QString raw = m_maskEdit->text().trimmed();
    if (raw.isEmpty())
    {
        return {"*"};
    }

    raw.replace(';', ' ');
    raw.replace(',', ' ');
    return raw.split(' ', Qt::SkipEmptyParts);
}

void ImageConverterDialog::onRefreshList()
{
    m_fileList->clear();
    m_previewImageLabel->clear();
    m_previewImageLabel->setText(tr("Keine Vorschau"));
    m_previewInfoLabel->clear();

    QString srcDir = m_sourceDirEdit->text().trimmed();
    QDir dir(srcDir);
    if (!dir.exists())
    {
        m_statusLabel->setText(tr("Directory not found."));
        return;
    }

    QStringList filters = parseMaskFilters();
    const QFileInfoList entries = dir.entryInfoList(filters, QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase);

    for (const QFileInfo &info : entries)
    {
        if (!MediaDetector::isImage(info.absoluteFilePath()))
        {
            continue;
        }

        QListWidgetItem *item = new QListWidgetItem(info.fileName(), m_fileList);
        item->setData(Qt::UserRole, info.absoluteFilePath());
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Checked);
    }

    m_statusLabel->setText(tr("%1 Dateien gefunden").arg(m_fileList->count()));

    if (m_fileList->count() > 0)
    {
        m_fileList->setCurrentRow(0);
    }
}

void ImageConverterDialog::onBrowseSource()
{
    QString dir = QFileDialog::getExistingDirectory(this, tr("Quellverzeichnis wählen"), m_sourceDirEdit->text());
    if (!dir.isEmpty())
    {
        m_sourceDirEdit->setText(dir);
        if (m_targetDirEdit->text().trimmed().isEmpty())
        {
            m_targetDirEdit->setText(dir);
        }
        onRefreshList();
    }
}

void ImageConverterDialog::onBrowseTarget()
{
    QString dir = QFileDialog::getExistingDirectory(this, tr("Zielverzeichnis waehlen"), m_targetDirEdit->text());
    if (!dir.isEmpty())
    {
        m_targetDirEdit->setText(dir);
    }
}

void ImageConverterDialog::onSelectAll()
{
    for (int i = 0; i < m_fileList->count(); ++i)
    {
        m_fileList->item(i)->setCheckState(Qt::Checked);
    }
}

void ImageConverterDialog::onSelectNone()
{
    for (int i = 0; i < m_fileList->count(); ++i)
    {
        m_fileList->item(i)->setCheckState(Qt::Unchecked);
    }
}

void ImageConverterDialog::onPreviewToggled(bool checked)
{
    if (!checked)
    {
        m_previewImageLabel->clear();
        m_previewImageLabel->setText(tr("Vorschau deaktiviert"));
        m_previewInfoLabel->clear();
    }
    else
    {
        updatePreview(m_fileList->currentItem());
    }
}

void ImageConverterDialog::onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous)
{
    Q_UNUSED(previous);
    updatePreview(current);
}

void ImageConverterDialog::updatePreview(QListWidgetItem *item)
{
    if (!m_previewCheckBox->isChecked())
    {
        return;
    }

    if (!item)
    {
        m_previewImageLabel->clear();
        m_previewImageLabel->setText(tr("Keine Vorschau"));
        m_previewInfoLabel->clear();
        return;
    }

    QString path = item->data(Qt::UserRole).toString();
    QImageReader reader(path);
    reader.setAutoTransform(true);
    QImage img = reader.read();
    if (img.isNull())
    {
        m_previewImageLabel->clear();
        m_previewImageLabel->setText(tr("Bild nicht lesbar"));
        m_previewInfoLabel->clear();
        return;
    }
    QSize avail = m_previewImageLabel->size() - QSize(10, 10);
    if (avail.width() < 20 || avail.height() < 20)
    {
        avail = QSize(260, 220);
    }
    QPixmap pix = QPixmap::fromImage(img).scaled(avail, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    m_previewImageLabel->setPixmap(pix);
    QFileInfo info(path);
    m_previewInfoLabel->setText(QString("%1 x %2 px | %3 KB")
                                    .arg(img.width())
                                    .arg(img.height())
                                    .arg(info.size() / 1024));
}
void ImageConverterDialog::onStartConversion()
{
    if (m_isRunning)
    {
        m_cancelRequested = true;
        m_statusLabel->setText(tr("Wird angehalten..."));
        return;
    }
    QString targetDir = m_targetDirEdit->text().trimmed();
    if (targetDir.isEmpty())
    {
        QMessageBox::warning(this, tr("Hinweis"), tr("Bitte gib ein Zielverzeichnis an."));
        return;
    }
    QList<QListWidgetItem *> checkedItems;
    for (int i = 0; i < m_fileList->count(); ++i)
    {
        QListWidgetItem *item = m_fileList->item(i);
        if (item->checkState() == Qt::Checked)
        {
            checkedItems.append(item);
        }
    }
    if (checkedItems.isEmpty())
    {
        QMessageBox::warning(this, tr("Hinweis"), tr("Bitte waehle mindestens eine Datei zur Konvertierung aus."));
        return;
    }
    QDir dir(targetDir);
    if (!dir.exists() && !dir.mkpath("."))
    {
        QMessageBox::critical(this, tr("Fehler"), tr("Zielverzeichnis konnte nicht erstellt werden."));
        return;
    }
    QString format = m_targetFormatCombo->currentText().toLower();
    bool overwrite = m_overwriteRadio->isChecked();
    bool renameMode = m_renameRadio->isChecked();
    bool wasPreviewChecked = m_previewCheckBox->isChecked();
    if (!wasPreviewChecked)
    {
        m_previewCheckBox->setChecked(true);
    }
    m_isRunning = true;
    m_cancelRequested = false;
    m_startBtn->setText(tr("Anhalten"));

    m_progressBar->setRange(0, checkedItems.size());
    m_progressBar->setValue(0);
    int successCount = 0;
    int errorCount = 0;
    for (int i = 0; i < checkedItems.size(); ++i)
    {
        if (m_cancelRequested)
        {
            break;
        }
        QListWidgetItem *item = checkedItems[i];
        QString srcPath = item->data(Qt::UserRole).toString();
        QFileInfo srcInfo(srcPath);
        m_fileList->setCurrentItem(item);
        m_fileList->scrollToItem(item, QAbstractItemView::EnsureVisible);
        updatePreview(item);
        m_statusLabel->setText(tr("Konvertiere (%1/%2): %3")
                                   .arg(i + 1)
                                   .arg(checkedItems.size())
                                   .arg(srcInfo.fileName()));
        m_progressBar->setValue(i + 1);

        QApplication::processEvents();
        QString baseName = srcInfo.completeBaseName();
        QString dstPath = dir.filePath(baseName + "." + format);
        if (QFileInfo::exists(dstPath))
        {
            if (renameMode)
            {
                int counter = 1;
                while (QFileInfo::exists(dstPath))
                {
                    dstPath = dir.filePath(QString("%1_%2.%3").arg(baseName).arg(counter).arg(format));
                    counter++;
                }
            }
            else if (!overwrite)
            {
                errorCount++;
                continue;
            }
        }
        QImageReader reader(srcPath);
        reader.setAutoTransform(true);
        QImage img = reader.read();
        if (img.isNull())
        {
            errorCount++;
        }
        else
        {
            const char *qtFormat = "PNG";
            int quality = -1;
            if (format == "jpg")
            {
                qtFormat = "JPG";
                quality = 90;
            }
            else if (format == "webp")
            {
                qtFormat = "WEBP";
                quality = 90;
            }
            else if (format == "bmp")
            {
                qtFormat = "BMP";
            }
            else if (format == "tiff")
            {
                qtFormat = "TIFF";
            }
            if (img.save(dstPath, qtFormat, quality))
            {
                successCount++;
                item->setCheckState(Qt::Unchecked);
            }
            else
            {
                errorCount++;
            }
        }
        QApplication::processEvents();
    }
    m_isRunning = false;
    m_startBtn->setText(tr("Konvertieren starten"));
    m_progressBar->setValue(0);
    if (!wasPreviewChecked)
    {
        m_previewCheckBox->setChecked(false);
    }
    if (m_cancelRequested)
    {
        m_statusLabel->setText(tr("Abgebrochen (%1 konvertiert)").arg(successCount));
    }
    else
    {
        m_statusLabel->setText(tr("Fertig: %1 konvertiert, %2 Fehler")
                                   .arg(successCount)
                                   .arg(errorCount));
    }
}
