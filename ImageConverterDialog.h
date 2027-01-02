#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>
#include <QProgressBar>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QRadioButton;

class ImageConverterDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ImageConverterDialog(const QString &initialSourceDir = QString(),
                                  const QString &initialTargetDir = QString(),
                                  QWidget *parent = nullptr);

private slots:
    void onRefreshList();
    void onBrowseSource();
    void onBrowseTarget();
    void onSelectAll();
    void onSelectNone();
    void onPreviewToggled(bool checked);
    void onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous);
    void onStartConversion();

private:
    void setupUi();
    QStringList parseMaskFilters() const;
    void updatePreview(QListWidgetItem *item);

    bool m_isRunning;
    bool m_cancelRequested;

    QProgressBar *m_progressBar;
    QLineEdit *m_sourceDirEdit;
    QPushButton *m_browseSourceBtn;
    QPushButton *m_rescanBtn;

    QLineEdit *m_targetDirEdit;
    QPushButton *m_browseTargetBtn;

    QLineEdit *m_maskEdit;
    QPushButton *m_selectAllBtn;
    QPushButton *m_selectNoneBtn;
    QCheckBox *m_previewCheckBox;

    QListWidget *m_fileList;
    QLabel *m_previewImageLabel;
    QLabel *m_previewInfoLabel;

    QComboBox *m_targetFormatCombo;
    QRadioButton *m_overwriteRadio;
    QRadioButton *m_renameRadio;

    QLabel *m_statusLabel;
    QPushButton *m_startBtn;
    QPushButton *m_closeBtn;
};
