#pragma once

#include <QAction>
#include <QCheckBox>
#include <QCloseEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QPoint>
#include <QProgressBar>
#include <QPushButton>
#include <QString>
#include <QSystemTrayIcon>
#include <atomic>

#include "FilePane.h"
#include "FileWorker.h"
#include "TerminalWidget.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onPaneActivated(FilePane *pane);
    void onSyncOtherPane(const QString &path);
    void onSwitchPane();
    void onPaneContextMenu(FilePane *pane, const QPoint &globalPos);
    void onOpenAddressBook();
    void onFilesDropped(const QStringList &sourcePaths, const QString &targetDir, bool moveFiles);
    void onOpenNetworkConnect();
    void onToggleTerminal();
    void onF3View();
    void onF4Edit();
    void onF5Copy();
    void onF6MoveRename();
    void onF7MkDir();
    void onF8Delete();
    void onF9NewFile();
    void onF10Pack();
    void onF11Unpack();
    void onStopJob();

    void onCopyPathToClipboard();
    void onShowProperties();

    void onSelectAll();
    void onInvertSelection();
    void onCompareDirectories();
    void onQuickSearch();
    void onMinimizeToTray();

    void onOpenImageViewer();
    void onOpenVideoViewer();
    void onOpenImageConverter();
    void onOpenDuplicateFinder();
    void onOpenShutdownTimer();

private:
    void setupUi();
    void setupMenus();
    void setupShortcuts();
    void setupTrayIcon();
    void loadSettings();
    void saveSettings();
    void applyTheme(const QString &themeName);

    FilePane *activePane() const;
    FilePane *inactivePane() const;
    void setJobRunningState(bool running);
    bool isArchiveFile(const QString &filePath) const;
    void finishJobAndRefresh(bool success, bool cancelled, const QString &title, const QString &errorMsg);
    OverwriteAction askOverwriteAction(const QString &targetFilePath);
    void selectLanguage(const QString &langCode);
    QString formatReadableSize(qint64 bytes);

    FilePane *m_leftPane;
    FilePane *m_rightPane;
    bool m_leftIsActive;
    QString m_currentTheme;

    QAction *m_themeLightAct;
    QAction *m_themeDarkAct;
    QAction *m_themeClassicAct;

    QPushButton *m_selectAllBtn;
    QPushButton *m_invertSelBtn;
    QLineEdit *m_searchEdit;
    QPushButton *m_searchBtn;
    QPushButton *m_trayBtn;

    QPushButton *m_f4Btn;
    QPushButton *m_f5Btn;
    QPushButton *m_f6Btn;
    QPushButton *m_f7Btn;
    QPushButton *m_f8Btn;
    QPushButton *m_f9Btn;
    QPushButton *m_f10Btn;
    QPushButton *m_f11Btn;
    QPushButton *m_stopBtn;

    TerminalWidget *m_terminalWidget;
    QAction *m_toggleTerminalAct;

    QProgressBar *m_progressBar;
    QLabel *m_jobStatusLabel;
    QCheckBox *m_shutdownAfterJobCheck;

    QSystemTrayIcon *m_trayIcon;
    QMenu *m_trayMenu;

    std::atomic<bool> m_jobRunning;
    std::atomic<bool> m_cancelRequested;
};
