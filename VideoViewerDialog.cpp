#include "VideoViewerDialog.h"

#include <QApplication>
#include <QAudioDevice>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QMediaDevices>
#include <QMessageBox>
#include <QPainter>
#include <QPen>
#include <QProcess>
#include <QShortcut>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

#include "MediaDetector.h"

VideoViewerDialog::VideoViewerDialog(const QStringList &selectedPaths, QWidget *parent)
    : QDialog(parent), m_currentIndex(-1), m_isSeeking(false)
{
    setWindowTitle(tr("Media Player"));
    resize(1024, 720);

    qApp->installEventFilter(this);

    setupUi();
    loadVideoList(selectedPaths);
}

VideoViewerDialog::~VideoViewerDialog()
{
    qApp->removeEventFilter(this);
    if (m_player)
    {
        m_player->stop();
        m_player->setVideoOutput(nullptr);
        m_player->setAudioOutput(nullptr);
        m_player->setSource(QUrl());
    }
}

void VideoViewerDialog::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(6);

    m_displayStack = new QStackedWidget(this);

    m_videoWidget = new QVideoWidget(this);
    m_videoWidget->setFocusPolicy(Qt::NoFocus);
    m_videoWidget->setStyleSheet("background-color: #000000;");

    m_audioCoverLabel = new QLabel(this);
    m_audioCoverLabel->setAlignment(Qt::AlignCenter);
    m_audioCoverLabel->setStyleSheet("background-color: #0d111a; border-radius: 6px;");

    m_displayStack->addWidget(m_videoWidget);
    m_displayStack->addWidget(m_audioCoverLabel);
    mainLayout->addWidget(m_displayStack, 1);

    m_player = new QMediaPlayer(this);
    m_audioOutput = new QAudioOutput(QMediaDevices::defaultAudioOutput(), this);
    m_audioOutput->setMuted(false);
    m_audioOutput->setVolume(0.8f);
    m_player->setAudioOutput(m_audioOutput);
    m_player->setVideoOutput(m_videoWidget);

    QHBoxLayout *seekLayout = new QHBoxLayout();
    m_positionSlider = new QSlider(Qt::Horizontal, this);
    m_positionSlider->setRange(0, 0);
    m_timeLabel = new QLabel("00:00 / 00:00", this);
    seekLayout->addWidget(m_positionSlider, 1);
    seekLayout->addWidget(m_timeLabel);
    mainLayout->addLayout(seekLayout);

    m_infoLabel = new QLabel(tr("Ready"), this);
    mainLayout->addWidget(m_infoLabel);

    QHBoxLayout *ctrlLayout = new QHBoxLayout();
    ctrlLayout->setSpacing(4);

    m_prevBtn = new QPushButton(tr("<< Previous"), this);
    m_playPauseBtn = new QPushButton(tr("Pause"), this);
    m_stopBtn = new QPushButton(tr("Stop"), this);
    m_nextBtn = new QPushButton(tr("Next >>"), this);
    m_rotLeftBtn = new QPushButton(tr("Rotate Left"), this);
    m_rotRightBtn = new QPushButton(tr("Rotate Right"), this);
    m_fullscreenBtn = new QPushButton(tr("Fullscreen (F11)"), this);
    m_closeBtn = new QPushButton(tr("Close"), this);

    m_volumeSlider = new QSlider(Qt::Horizontal, this);
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setMaximumWidth(100);

    connect(m_volumeSlider, &QSlider::valueChanged, this, [this](int value)
            {
        if (m_audioOutput)
        {
            m_audioOutput->setMuted(value == 0);
            m_audioOutput->setVolume(static_cast<float>(value) / 100.0f);
        } });
    m_volumeSlider->setValue(80);

    ctrlLayout->addWidget(m_prevBtn);
    ctrlLayout->addWidget(m_playPauseBtn);
    ctrlLayout->addWidget(m_stopBtn);
    ctrlLayout->addWidget(m_nextBtn);
    ctrlLayout->addSpacing(8);
    ctrlLayout->addWidget(m_rotLeftBtn);
    ctrlLayout->addWidget(m_rotRightBtn);
    ctrlLayout->addSpacing(8);
    ctrlLayout->addWidget(new QLabel(tr("Vol:"), this));
    ctrlLayout->addWidget(m_volumeSlider);
    ctrlLayout->addSpacing(8);
    ctrlLayout->addWidget(m_fullscreenBtn);
    ctrlLayout->addStretch(1);
    ctrlLayout->addWidget(m_closeBtn);

    mainLayout->addLayout(ctrlLayout);

    connect(m_prevBtn, &QPushButton::clicked, this, &VideoViewerDialog::onPrevVideo);
    connect(m_playPauseBtn, &QPushButton::clicked, this, &VideoViewerDialog::onPlayPause);
    connect(m_stopBtn, &QPushButton::clicked, this, &VideoViewerDialog::onStop);
    connect(m_nextBtn, &QPushButton::clicked, this, &VideoViewerDialog::onNextVideo);
    connect(m_rotLeftBtn, &QPushButton::clicked, this, &VideoViewerDialog::onRotateLeft);
    connect(m_rotRightBtn, &QPushButton::clicked, this, &VideoViewerDialog::onRotateRight);
    connect(m_fullscreenBtn, &QPushButton::clicked, this, &VideoViewerDialog::onToggleFullscreen);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::close);

    connect(m_positionSlider, &QSlider::sliderPressed, this, [this]()
            { m_isSeeking = true; });
    connect(m_positionSlider, &QSlider::sliderReleased, this, [this]()
            {
        m_isSeeking = false;
        m_player->setPosition(m_positionSlider->value()); });

    connect(m_player, &QMediaPlayer::positionChanged, this, &VideoViewerDialog::onPositionChanged);
    connect(m_player, &QMediaPlayer::durationChanged, this, &VideoViewerDialog::onDurationChanged);
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state)
            { m_playPauseBtn->setText(state == QMediaPlayer::PlayingState ? tr("Pause") : tr("Play")); });

    connect(m_player, &QMediaPlayer::tracksChanged, this, [this]()
            {
        if (m_player->hasAudio())
        {
            m_player->setActiveAudioTrack(0);
            if (m_audioOutput)
            {
                m_audioOutput->setMuted(m_volumeSlider->value() == 0);
                m_audioOutput->setVolume(static_cast<float>(m_volumeSlider->value()) / 100.0f);
            }
        } });

    QShortcut *f11Shortcut = new QShortcut(QKeySequence(Qt::Key_F11), this);
    f11Shortcut->setContext(Qt::WindowShortcut);
    connect(f11Shortcut, &QShortcut::activated, this, &VideoViewerDialog::onToggleFullscreen);

    QShortcut *escShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    escShortcut->setContext(Qt::WindowShortcut);
    connect(escShortcut, &QShortcut::activated, this, [this]()
            {
        if (m_videoWidget->isFullScreen())
        {
            m_videoWidget->setFullScreen(false);
        }
        else if (isFullScreen())
        {
            showNormal();
        } });
}

QPixmap VideoViewerDialog::createAudioArtwork(const QFileInfo &info) const
{
    const qreal dpr = devicePixelRatioF();
    const int w = 680;
    const int h = 440;

    QPixmap pix(static_cast<int>(w * dpr), static_cast<int>(h * dpr));
    pix.setDevicePixelRatio(dpr);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Moderner dunkler Farbverlauf
    QLinearGradient bgGrad(0, 0, w, h);
    bgGrad.setColorAt(0.0, QColor("#1b253d"));
    bgGrad.setColorAt(0.5, QColor("#121827"));
    bgGrad.setColorAt(1.0, QColor("#0b0f17"));
    p.setBrush(bgGrad);
    p.setPen(QPen(QColor("#2b7de9"), 2));
    p.drawRoundedRect(4, 4, w - 8, h - 8, 18, 18);

    // Dekorative Equalizer-Balken links und rechts neben der Schallplatte
    p.setPen(Qt::NoPen);
    const int barHeights[] = {36, 68, 95, 52, 82, 44};
    for (int i = 0; i < 6; ++i)
    {
        int bh = barHeights[i];
        p.setBrush(QColor(43, 125, 233, 110));
        p.drawRoundedRect(95 + i * 16, 185 - bh / 2, 9, bh, 4, 4);
        p.drawRoundedRect(w - 104 - i * 16, 185 - bh / 2, 9, bh, 4, 4);
    }

    // Schallplatte / Leuchtring in der Mitte
    QPoint center(w / 2, 185);
    p.setBrush(QColor("#151b28"));
    p.setPen(QPen(QColor("#2b7de9"), 4));
    p.drawEllipse(center, 96, 96);

    p.setPen(QPen(QColor(122, 167, 247, 85), 2));
    p.drawEllipse(center, 74, 74);
    p.drawEllipse(center, 52, 52);

    // Musik-Symbol in der Mitte
    p.setPen(QColor("#ffffff"));
    QFont iconFont("Sans", 38, QFont::Bold);
    p.setFont(iconFont);
    p.drawText(QRect(center.x() - 48, center.y() - 48, 96, 96), Qt::AlignCenter, "♫");

    // Songtitel / Dateiname
    QFont titleFont("Sans", 15, QFont::Bold);
    p.setFont(titleFont);
    p.setPen(QColor("#ffffff"));
    QString title = p.fontMetrics().elidedText(info.completeBaseName(), Qt::ElideMiddle, w - 80);
    p.drawText(QRect(40, 310, w - 80, 36), Qt::AlignCenter, title);

    // Format-Badge
    QFont subFont("Sans", 10, QFont::Bold);
    p.setFont(subFont);
    p.setPen(QColor("#7aa7f7"));
    QString ext = info.suffix().isEmpty() ? "AUDIO" : info.suffix().toUpper();
    p.drawText(QRect(40, 350, w - 80, 28), Qt::AlignCenter,
               QString("AUDIO • %1").arg(ext));

    return pix;
}

void VideoViewerDialog::loadVideoList(const QStringList &selectedPaths)
{
    m_videoFiles.clear();
    m_currentIndex = -1;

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
            QStringList dirMedia;
            while (it.hasNext())
            {
                QString filePath = it.next();
                if (MediaDetector::isMedia(filePath))
                {
                    dirMedia.append(filePath);
                }
            }
            dirMedia.sort(Qt::CaseInsensitive);
            m_videoFiles.append(dirMedia);
        }
        else if (info.isFile() && MediaDetector::isMedia(path))
        {
            m_videoFiles.append(info.absoluteFilePath());
        }
    }

    m_videoFiles.removeDuplicates();

    if (!m_videoFiles.isEmpty())
    {
        m_currentIndex = 0;
        playCurrentVideo();
    }
    else
    {
        m_infoLabel->setText(tr("No media files found."));
    }
}

void VideoViewerDialog::playCurrentVideo()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_videoFiles.size())
    {
        return;
    }
    QString path = m_videoFiles.at(m_currentIndex);
    QFileInfo info(path);
    bool isAudioFile = MediaDetector::isAudio(path);
    if (isAudioFile)
    {
        if (m_videoWidget->isFullScreen())
        {
            m_videoWidget->setFullScreen(false);
        }
        m_audioCoverLabel->setPixmap(createAudioArtwork(info));
        m_displayStack->setCurrentWidget(m_audioCoverLabel);
        m_rotLeftBtn->setEnabled(false);
        m_rotRightBtn->setEnabled(false);
    }
    else
    {
        m_displayStack->setCurrentWidget(m_videoWidget);
        m_rotLeftBtn->setEnabled(true);
        m_rotRightBtn->setEnabled(true);
    }
    m_player->setSource(QUrl::fromLocalFile(path));
    if (m_audioOutput)
    {
        m_audioOutput->setMuted(m_volumeSlider->value() == 0);
        m_audioOutput->setVolume(static_cast<float>(m_volumeSlider->value()) / 100.0f);
    }
    m_player->play();
    setWindowTitle(tr("Media Player - %1 (%2 / %3)")
                       .arg(info.fileName())
                       .arg(m_currentIndex + 1)
                       .arg(m_videoFiles.size()));
    m_infoLabel->setText(path);
}
void VideoViewerDialog::onPrevVideo()
{
    if (m_videoFiles.isEmpty())
    {
        return;
    }
    m_currentIndex = (m_currentIndex - 1 + m_videoFiles.size()) % m_videoFiles.size();
    playCurrentVideo();
}
void VideoViewerDialog::onNextVideo()
{
    if (m_videoFiles.isEmpty())
    {
        return;
    }
    m_currentIndex = (m_currentIndex + 1) % m_videoFiles.size();
    playCurrentVideo();
}
void VideoViewerDialog::onPlayPause()
{
    if (m_player->playbackState() == QMediaPlayer::PlayingState)
    {
        m_player->pause();
    }
    else
    {
        m_player->play();
    }
}
void VideoViewerDialog::onStop()
{
    m_player->stop();
}
void VideoViewerDialog::rotateCurrentVideo(bool clockwise)
{
    if (m_currentIndex < 0 || m_currentIndex >= m_videoFiles.size())
    {
        return;
    }
    QString path = m_videoFiles.at(m_currentIndex);
    if (MediaDetector::isAudio(path))
    {
        return;
    }
    QFileInfo info(path);
    QString suffix = info.suffix().isEmpty() ? "mp4" : info.suffix();
    QString tempPath = info.dir().filePath(info.completeBaseName() + "_rot_tmp." + suffix);
    m_player->stop();
    m_player->setSource(QUrl());
    m_infoLabel->setText(tr("Rotating video via FFmpeg, please wait..."));
    repaint();
    QString transpose = clockwise ? "transpose=1" : "transpose=2";
    QProcess proc;
    proc.start("ffmpeg", {"-y", "-i", path, "-vf", transpose, "-c:a", "copy", tempPath});
    proc.waitForFinished(-1);
    if (proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0 && QFile::exists(tempPath))
    {
        QFile::remove(path);
        QFile::rename(tempPath, path);
        playCurrentVideo();
    }
    else
    {
        QFile::remove(tempPath);
        QMessageBox::warning(this, tr("Error"), tr("Video rotation failed (check FFmpeg)."));
        playCurrentVideo();
    }
}
void VideoViewerDialog::onRotateLeft()
{
    rotateCurrentVideo(false);
}
void VideoViewerDialog::onRotateRight()
{
    rotateCurrentVideo(true);
}
void VideoViewerDialog::onPositionChanged(qint64 pos)
{
    if (!m_isSeeking)
    {
        m_positionSlider->setValue(static_cast<int>(pos));
    }
    qint64 dur = m_player->duration();
    auto fmt = [](qint64 ms)
    {
        qint64 sec = ms / 1000;
        return QString("%1:%2")
            .arg(sec / 60, 2, 10, QChar('0'))
            .arg(sec % 60, 2, 10, QChar('0'));
    };
    m_timeLabel->setText(QString("%1 / %2").arg(fmt(pos), fmt(dur)));
}
void VideoViewerDialog::onDurationChanged(qint64 duration)
{
    m_positionSlider->setRange(0, static_cast<int>(duration));
}
void VideoViewerDialog::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space)
    {
        onPlayPause();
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
bool VideoViewerDialog::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::KeyPress)
    {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_F11)
        {
            onToggleFullscreen();
            return true;
        }
        if (keyEvent->key() == Qt::Key_Escape && (m_videoWidget->isFullScreen() || isFullScreen()))
        {
            m_videoWidget->setFullScreen(false);
            showNormal();
            return true;
        }
        if (keyEvent->key() == Qt::Key_Space)
        {
            onPlayPause();
            return true;
        }
    }
    return QDialog::eventFilter(obj, event);
}
void VideoViewerDialog::onToggleFullscreen()
{
    if (m_displayStack->currentWidget() == m_audioCoverLabel)
    {
        if (isFullScreen())
        {
            showNormal();
        }
        else
        {
            showFullScreen();
        }
        return;
    }
    if (m_videoWidget->isFullScreen())
    {
        m_videoWidget->setFullScreen(false);
    }
    else
    {
        m_videoWidget->setFullScreen(true);
    }
}
void VideoViewerDialog::closeEvent(QCloseEvent *event)
{
    qApp->removeEventFilter(this);
    if (m_videoWidget && m_videoWidget->isFullScreen())
    {
        m_videoWidget->setFullScreen(false);
    }
    if (m_player)
    {
        m_player->stop();
        m_player->setVideoOutput(nullptr);
        m_player->setAudioOutput(nullptr);
        m_player->setSource(QUrl());
    }
    QDialog::closeEvent(event);
}