#pragma once

#include <QAudioOutput>
#include <QDialog>
#include <QFileInfo>
#include <QKeyEvent>
#include <QLabel>
#include <QMediaPlayer>
#include <QPixmap>
#include <QPushButton>
#include <QSlider>
#include <QStackedWidget>
#include <QString>
#include <QStringList>
#include <QVideoWidget>

class VideoViewerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit VideoViewerDialog(const QStringList &selectedPaths, QWidget *parent = nullptr);
    ~VideoViewerDialog() override;

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void onPrevVideo();
    void onNextVideo();
    void onPlayPause();
    void onStop();
    void onRotateLeft();
    void onRotateRight();
    void onToggleFullscreen();
    void onPositionChanged(qint64 pos);
    void onDurationChanged(qint64 duration);

private:
    void setupUi();
    void playCurrentVideo();
    void rotateCurrentVideo(bool clockwise);
    void loadVideoList(const QStringList &selectedPaths);
    QPixmap createAudioArtwork(const QFileInfo &info) const;

    QStringList m_videoFiles;
    int m_currentIndex;
    bool m_isSeeking;

    QMediaPlayer *m_player;
    QAudioOutput *m_audioOutput;
    QStackedWidget *m_displayStack;
    QVideoWidget *m_videoWidget;
    QLabel *m_audioCoverLabel;

    QSlider *m_positionSlider;
    QSlider *m_volumeSlider;
    QLabel *m_timeLabel;
    QLabel *m_infoLabel;

    QPushButton *m_prevBtn;
    QPushButton *m_playPauseBtn;
    QPushButton *m_stopBtn;
    QPushButton *m_nextBtn;
    QPushButton *m_rotLeftBtn;
    QPushButton *m_rotRightBtn;
    QPushButton *m_fullscreenBtn;
    QPushButton *m_closeBtn;
};
