#pragma once

#include <QDialog>
#include <QEvent>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSpinBox>
#include <QString>
#include <QStringList>
#include <QTimer>

class ImageViewerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ImageViewerDialog(const QStringList &selectedPaths, QWidget *parent = nullptr);

    ~ImageViewerDialog() override;

protected:
    void closeEvent(QCloseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void onPrevImage();
    void onNextImage();
    void onZoomIn();
    void onZoomOut();
    void onFitWindow();
    void onOriginalSize();
    void onRotateLeft();
    void onRotateRight();
    void onToggleSlideshow();
    void onSlideshowTick();
    void onToggleFullscreen();

private:
    void setupUi();
    void showCurrentImage();
    void updateScaledPixmap();
    void promptSaveIfModified();
    void loadImageList(const QStringList &selectedPaths);

    QStringList m_imageFiles;
    int m_currentIndex;
    QImage m_currentImage;
    double m_zoomFactor;
    bool m_fitToWindow;
    int m_rotationAngle;

    QLabel *m_fullscreenOverlay;
    QScrollArea *m_scrollArea;
    QLabel *m_imageLabel;
    QLabel *m_infoLabel;
    QTimer *m_slideshowTimer;

    QPushButton *m_prevBtn;
    QPushButton *m_nextBtn;
    QPushButton *m_zoomInBtn;
    QPushButton *m_zoomOutBtn;
    QPushButton *m_fitBtn;
    QPushButton *m_origBtn;
    QPushButton *m_rotLeftBtn;
    QPushButton *m_rotRightBtn;
    QPushButton *m_slideshowBtn;
    QSpinBox *m_intervalSpin;
    QPushButton *m_fullscreenBtn;
    QPushButton *m_closeBtn;
};
