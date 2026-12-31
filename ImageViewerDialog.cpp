#include "ImageViewerDialog.h"

#include <QApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImageReader>
#include <QKeyEvent>
#include <QMessageBox>
#include <QPixmap>
#include <QResizeEvent>
#include <QScreen>
#include <QSettings>
#include <QTransform>
#include <QVBoxLayout>
#include <QCloseEvent>

#include "MediaDetector.h"

ImageViewerDialog::ImageViewerDialog(const QStringList &selectedPaths, QWidget *parent)
    : QDialog(parent), m_currentIndex(-1), m_zoomFactor(1.0), m_fitToWindow(true), m_rotationAngle(0), m_fullscreenOverlay(nullptr), m_scrollArea(nullptr), m_imageLabel(nullptr), m_infoLabel(nullptr), m_slideshowTimer(nullptr), m_intervalSpin(nullptr)
{
    setWindowTitle(tr("Image Viewer"));
    resize(1024, 720);

    setupUi();

    loadImageList(selectedPaths);

    QSettings settings("LinuxFileCommander", "ImageViewer");
    int intervalSec = qBound(1, settings.value("slideshowIntervalSec", 3).toInt(), 60);

    m_slideshowTimer = new QTimer(this);
    m_slideshowTimer->setInterval(intervalSec * 1000);
    connect(m_slideshowTimer, &QTimer::timeout, this, &ImageViewerDialog::onSlideshowTick);

    if (m_intervalSpin)
    {
        m_intervalSpin->setValue(intervalSec);
    }

    qApp->installEventFilter(this);

    if (!m_imageFiles.isEmpty())
    {
        showCurrentImage();
    }
    else if (m_imageLabel)
    {
        m_imageLabel->setText(tr("No images found in this directory."));
    }
}

ImageViewerDialog::~ImageViewerDialog()
{
    qApp->removeEventFilter(this);
    if (m_fullscreenOverlay)
    {
        delete m_fullscreenOverlay;
        m_fullscreenOverlay = nullptr;
    }
}

void ImageViewerDialog::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(6);

    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setAlignment(Qt::AlignCenter);
    m_scrollArea->setBackgroundRole(QPalette::Dark);
    m_scrollArea->setWidgetResizable(false);

    m_imageLabel = new QLabel(this);
    m_imageLabel->setAlignment(Qt::AlignCenter);
    m_scrollArea->setWidget(m_imageLabel);

    mainLayout->addWidget(m_scrollArea, 1);

    m_infoLabel = new QLabel(tr("Ready"), this);
    mainLayout->addWidget(m_infoLabel);

    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(4);

    m_prevBtn = new QPushButton(tr("<< Previous"), this);
    m_nextBtn = new QPushButton(tr("Next >>"), this);
    m_zoomInBtn = new QPushButton(tr("Zoom +"), this);
    m_zoomOutBtn = new QPushButton(tr("Zoom -"), this);
    m_fitBtn = new QPushButton(tr("Fit to Window"), this);
    m_origBtn = new QPushButton(tr("100%"), this);
    m_rotLeftBtn = new QPushButton(tr("Rotate Left"), this);
    m_rotRightBtn = new QPushButton(tr("Rotate Right"), this);
    m_slideshowBtn = new QPushButton(tr("Slideshow"), this);

    m_intervalSpin = new QSpinBox(this);
    m_intervalSpin->setRange(1, 60);
    m_intervalSpin->setValue(3);
    m_intervalSpin->setSuffix(tr(" s"));
    m_intervalSpin->setToolTip(tr("Slideshow interval in seconds"));
    m_intervalSpin->setMaximumWidth(68);

    m_fullscreenBtn = new QPushButton(tr("Fullscreen (F11)"), this);
    m_closeBtn = new QPushButton(tr("Close"), this);

    btnLayout->addWidget(m_prevBtn);
    btnLayout->addWidget(m_nextBtn);
    btnLayout->addSpacing(8);
    btnLayout->addWidget(m_zoomInBtn);
    btnLayout->addWidget(m_zoomOutBtn);
    btnLayout->addWidget(m_fitBtn);
    btnLayout->addWidget(m_origBtn);
    btnLayout->addSpacing(8);
    btnLayout->addWidget(m_rotLeftBtn);
    btnLayout->addWidget(m_rotRightBtn);
    btnLayout->addSpacing(8);
    btnLayout->addWidget(m_slideshowBtn);
    btnLayout->addWidget(m_intervalSpin);
    btnLayout->addWidget(m_fullscreenBtn);
    btnLayout->addStretch(1);
    btnLayout->addWidget(m_closeBtn);

    mainLayout->addLayout(btnLayout);

    connect(m_prevBtn, &QPushButton::clicked, this, &ImageViewerDialog::onPrevImage);
    connect(m_nextBtn, &QPushButton::clicked, this, &ImageViewerDialog::onNextImage);
    connect(m_zoomInBtn, &QPushButton::clicked, this, &ImageViewerDialog::onZoomIn);
    connect(m_zoomOutBtn, &QPushButton::clicked, this, &ImageViewerDialog::onZoomOut);
    connect(m_fitBtn, &QPushButton::clicked, this, &ImageViewerDialog::onFitWindow);
    connect(m_origBtn, &QPushButton::clicked, this, &ImageViewerDialog::onOriginalSize);
    connect(m_rotLeftBtn, &QPushButton::clicked, this, &ImageViewerDialog::onRotateLeft);
    connect(m_rotRightBtn, &QPushButton::clicked, this, &ImageViewerDialog::onRotateRight);
    connect(m_slideshowBtn, &QPushButton::clicked, this, &ImageViewerDialog::onToggleSlideshow);
    connect(m_intervalSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int sec)
            {
        if (m_slideshowTimer)
        {
            m_slideshowTimer->setInterval(sec * 1000);
        }
        QSettings settings("LinuxFileCommander", "ImageViewer");
        settings.setValue("slideshowIntervalSec", sec); });
    connect(m_fullscreenBtn, &QPushButton::clicked, this, &ImageViewerDialog::onToggleFullscreen);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::close);
}

void ImageViewerDialog::loadImageList(const QStringList &selectedPaths)
{
    m_imageFiles.clear();
    m_currentIndex = -1;

    if (selectedPaths.isEmpty())
    {
        return;
    }

    // Prüfen, ob nur eine einzige Datei ohne Mehrfachauswahl übergeben wurde:
    // Falls gewünscht, trotzdem NUR die markierten Elemente nehmen:
    for (const QString &path : selectedPaths)
    {
        QFileInfo info(path);
        if (!info.exists())
        {
            continue;
        }

        if (info.isDir())
        {
            QDirIterator it(path,
                            QDir::Files | QDir::Readable | QDir::NoDotAndDotDot,
                            QDirIterator::Subdirectories);
            QStringList dirImages;
            while (it.hasNext())
            {
                QString filePath = it.next();
                if (MediaDetector::isImage(filePath))
                {
                    dirImages.append(filePath);
                }
            }
            dirImages.sort(Qt::CaseInsensitive);
            m_imageFiles.append(dirImages);
        }
        else if (info.isFile() && MediaDetector::isImage(path))
        {
            m_imageFiles.append(info.absoluteFilePath());
        }
    }

    // Doppelte Einträge entfernen, falls ein Ordner und darin liegende Dateien markiert wurden
    m_imageFiles.removeDuplicates();

    if (!m_imageFiles.isEmpty())
    {
        m_currentIndex = 0;
        showCurrentImage();
    }
    else
    {
        m_imageLabel->setText(tr("No images found in this directory."));
    }
}

void ImageViewerDialog::showCurrentImage()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_imageFiles.size())
    {
        return;
    }

    QString path = m_imageFiles.at(m_currentIndex);
    QImageReader reader(path);
    reader.setAutoTransform(true);
    QImage img = reader.read();

    QFileInfo info(path);
    if (img.isNull())
    {
        m_currentImage = QImage();
        m_imageLabel->setText(tr("Could not load image: %1").arg(info.fileName()));
        m_infoLabel->setText(path);
        return;
    }

    m_currentImage = img;
    m_rotationAngle = 0;
    updateScaledPixmap();

    setWindowTitle(tr("Image Viewer - %1 (%2 / %3)")
                       .arg(info.fileName())
                       .arg(m_currentIndex + 1)
                       .arg(m_imageFiles.size()));

    m_infoLabel->setText(tr("%1 | %2 x %3 px | %4 KB")
                             .arg(info.fileName())
                             .arg(m_currentImage.width())
                             .arg(m_currentImage.height())
                             .arg(info.size() / 1024));
}

void ImageViewerDialog::updateScaledPixmap()
{
    if (m_currentImage.isNull())
    {
        return;
    }

    QImage displayImg = m_currentImage;
    if (m_rotationAngle != 0)
    {
        QTransform transform;
        transform.rotate(m_rotationAngle);
        displayImg = displayImg.transformed(transform, Qt::SmoothTransformation);
    }

    qreal dpr = devicePixelRatioF();
    if (dpr < 1.0)
    {
        dpr = 1.0;
    }

    QSize logicalTargetSize;
    if (m_fitToWindow)
    {
        QSize avail = m_scrollArea->viewport()->size() - QSize(12, 12);
        if (avail.width() > 20 && avail.height() > 20)
        {
            logicalTargetSize = displayImg.size().scaled(avail, Qt::KeepAspectRatio);
        }
        else
        {
            logicalTargetSize = displayImg.size();
        }
    }
    else
    {
        logicalTargetSize = displayImg.size() * m_zoomFactor;
    }

    if (logicalTargetSize.width() > 1 && logicalTargetSize.height() > 1)
    {
        QSize physicalTargetSize = logicalTargetSize * dpr;
        QImage scaledImg = displayImg.scaled(
            physicalTargetSize,
            Qt::KeepAspectRatio,
            Qt::SmoothTransformation);
        scaledImg.setDevicePixelRatio(dpr);

        QPixmap pix = QPixmap::fromImage(scaledImg);
        m_imageLabel->setPixmap(pix);
        m_imageLabel->resize(logicalTargetSize);
    }

    if (m_fullscreenOverlay && m_fullscreenOverlay->isVisible())
    {
        qreal fullDpr = m_fullscreenOverlay->devicePixelRatioF();
        if (fullDpr < 1.0)
        {
            fullDpr = 1.0;
        }
        QSize fullLogicalSize = m_fullscreenOverlay->geometry().size();
        if (fullLogicalSize.width() > 20 && fullLogicalSize.height() > 20)
        {
            QImage fullScaled = displayImg.scaled(
                fullLogicalSize * fullDpr,
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation);
            fullScaled.setDevicePixelRatio(fullDpr);
            m_fullscreenOverlay->setPixmap(QPixmap::fromImage(fullScaled));
        }
    }
}

void ImageViewerDialog::onPrevImage()
{
    if (m_imageFiles.isEmpty())
    {
        return;
    }

    promptSaveIfModified();
    m_currentIndex = (m_currentIndex - 1 + m_imageFiles.size()) % m_imageFiles.size();
    showCurrentImage();
}

void ImageViewerDialog::onNextImage()
{
    if (m_imageFiles.isEmpty())
    {
        return;
    }

    promptSaveIfModified();
    m_currentIndex = (m_currentIndex + 1) % m_imageFiles.size();
    showCurrentImage();
}

void ImageViewerDialog::onZoomIn()
{
    m_fitToWindow = false;
    m_zoomFactor *= 1.25;
    updateScaledPixmap();
}

void ImageViewerDialog::onZoomOut()
{
    m_fitToWindow = false;
    m_zoomFactor *= 0.8;
    if (m_zoomFactor < 0.05)
    {
        m_zoomFactor = 0.05;
    }
    updateScaledPixmap();
}

void ImageViewerDialog::onFitWindow()
{
    m_fitToWindow = true;
    m_zoomFactor = 1.0;
    updateScaledPixmap();
}

void ImageViewerDialog::onOriginalSize()
{
    m_fitToWindow = false;
    m_zoomFactor = 1.0;
    updateScaledPixmap();
}

void ImageViewerDialog::onRotateLeft()
{
    m_rotationAngle = (m_rotationAngle - 90 + 360) % 360;
    updateScaledPixmap();
}
void ImageViewerDialog::onRotateRight()
{
    m_rotationAngle = (m_rotationAngle + 90) % 360;
    updateScaledPixmap();
}
void ImageViewerDialog::onToggleSlideshow()
{
    if (m_slideshowTimer->isActive())
    {
        m_slideshowTimer->stop();
        m_slideshowBtn->setText(tr("Slideshow"));
    }
    else
    {
        m_slideshowTimer->start();
        m_slideshowBtn->setText(tr("Stop Slideshow"));
    }
}
void ImageViewerDialog::onSlideshowTick()
{
    onNextImage();
}
void ImageViewerDialog::onToggleFullscreen()
{
    if (!m_fullscreenOverlay)
    {
        if (m_currentImage.isNull())
        {
            return;
        }

        m_fullscreenOverlay = new QLabel(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
        m_fullscreenOverlay->setStyleSheet("background-color: #000000;");
        m_fullscreenOverlay->setAlignment(Qt::AlignCenter);

        QScreen *scr = screen();
        if (!scr)
        {
            scr = QGuiApplication::primaryScreen();
        }
        QRect geo = scr ? scr->geometry() : QRect(0, 0, 1920, 1080);

        m_fullscreenOverlay->setGeometry(geo);
        m_fullscreenOverlay->show();
        m_fullscreenOverlay->raise();
        m_fullscreenOverlay->activateWindow();

        updateScaledPixmap();
    }
    else
    {
        m_fullscreenOverlay->close();
        m_fullscreenOverlay->deleteLater();
        m_fullscreenOverlay = nullptr;
    }
}

bool ImageViewerDialog::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::KeyPress)
    {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_F11)
        {
            onToggleFullscreen();
            return true;
        }
        if (keyEvent->key() == Qt::Key_Escape && m_fullscreenOverlay)
        {
            onToggleFullscreen();
            return true;
        }
        if (m_fullscreenOverlay)
        {
            if (keyEvent->key() == Qt::Key_Left)
            {
                onPrevImage();
                return true;
            }
            if (keyEvent->key() == Qt::Key_Right || keyEvent->key() == Qt::Key_Space)
            {
                onNextImage();
                return true;
            }
        }
    }
    return QDialog::eventFilter(obj, event);
}
void ImageViewerDialog::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Left)
    {
        onPrevImage();
        return;
    }
    if (event->key() == Qt::Key_Right || event->key() == Qt::Key_Space)
    {
        onNextImage();
        return;
    }
    if (event->key() == Qt::Key_F11)
    {
        onToggleFullscreen();
        return;
    }
    if (event->key() == Qt::Key_Escape && isFullScreen())
    {
        showNormal();
        return;
    }
    QDialog::keyPressEvent(event);
}
void ImageViewerDialog::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    if (m_fitToWindow)
    {
        updateScaledPixmap();
    }
}

void ImageViewerDialog::closeEvent(QCloseEvent *event)
{
    promptSaveIfModified();
    QDialog::closeEvent(event);
}

void ImageViewerDialog::promptSaveIfModified()
{
    if (m_currentImage.isNull() || m_rotationAngle == 0)
    {
        return;
    }

    if (m_currentIndex < 0 || m_currentIndex >= m_imageFiles.size())
    {
        return;
    }

    QString path = m_imageFiles.at(m_currentIndex);
    QFileInfo info(path);

    QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        tr("Änderungen speichern"),
        tr("Das Bild '%1' wurde gedreht.\nMöchtest du die Änderung speichern?").arg(info.fileName()),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes);

    if (reply == QMessageBox::Yes)
    {
        QTransform transform;
        transform.rotate(m_rotationAngle);
        QImage rotatedImg = m_currentImage.transformed(transform, Qt::SmoothTransformation);

        if (rotatedImg.save(path))
        {
            m_currentImage = rotatedImg;
            m_rotationAngle = 0;
        }
        else
        {
            QMessageBox::warning(this, tr("Fehler"),
                                 tr("Das Bild '%1' konnte nicht gespeichert werden.").arg(info.fileName()));
        }
    }
}
