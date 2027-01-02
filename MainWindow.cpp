#include "MainWindow.h"

#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeySequence>
#include <QMenuBar>
#include <QMessageBox>
#include <QProcess>
#include <QSettings>
#include <QShortcut>
#include <QSplitter>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>
#include <thread>
#include <QDirIterator>
#include <QTimer>

#include "AddressBookDialog.h"
#include "DuplicateFinderDialog.h"
#include "ImageConverterDialog.h"
#include "ImageViewerDialog.h"
#include "MediaDetector.h"
#include "NetworkConnectDialog.h"
#include "SearchDialog.h"
#include "ShutdownTimerDialog.h"
#include "VideoViewerDialog.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_leftIsActive(true), m_currentTheme("light"), m_themeLightAct(nullptr), m_themeDarkAct(nullptr), m_themeClassicAct(nullptr), m_toggleTerminalAct(nullptr), m_jobRunning(false), m_cancelRequested(false)
{
    setWindowTitle("Linux FileCommander");
    resize(1280, 800);
    setWindowIcon(qApp->windowIcon());
    setupUi();
    setupMenus();
    setupShortcuts();
    setupTrayIcon();
    loadSettings();

    onPaneActivated(m_leftIsActive ? m_leftPane : m_rightPane);
    QTimer::singleShot(0, this, [this]()
                       {
        raise();
        activateWindow();
        FilePane *pane = m_leftIsActive ? m_leftPane : m_rightPane;
        if (pane)
        {
            pane->focusFileList();
        } });
}

MainWindow::~MainWindow()
{
    m_cancelRequested.store(true);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_jobRunning.load())
    {
        QMessageBox::StandardButton reply = QMessageBox::question(
            this, tr("Job running"),
            tr("A file operation is still running. Really exit?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);

        if (reply != QMessageBox::Yes)
        {
            event->ignore();
            return;
        }
        m_cancelRequested.store(true);
    }

    saveSettings();
    event->accept();
}

void MainWindow::setupUi()
{
    QWidget *central = new QWidget(this);
    setCentralWidget(central);

    QVBoxLayout *mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(6, 6, 6, 6);
    mainLayout->setSpacing(6);

    QSplitter *splitter = new QSplitter(Qt::Horizontal, this);
    m_leftPane = new FilePane(true, this);
    m_rightPane = new FilePane(false, this);

    splitter->addWidget(m_leftPane);
    splitter->addWidget(m_rightPane);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);

    mainLayout->addWidget(splitter, 1);

    QHBoxLayout *actionBarLayout = new QHBoxLayout();
    actionBarLayout->setSpacing(6);

    m_selectAllBtn = new QPushButton(tr("Alle markieren"), this);
    m_invertSelBtn = new QPushButton(tr("Auswahl umkehren"), this);
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(tr("Dateisuche (z. B. *.pdf)..."));
    m_searchBtn = new QPushButton(tr("Suchen"), this);
    m_trayBtn = new QPushButton(tr("Systray"), this);

    actionBarLayout->addWidget(m_selectAllBtn);
    actionBarLayout->addWidget(m_invertSelBtn);
    actionBarLayout->addSpacing(12);
    actionBarLayout->addWidget(m_searchEdit, 1);
    actionBarLayout->addWidget(m_searchBtn);
    actionBarLayout->addSpacing(12);
    actionBarLayout->addWidget(m_trayBtn);

    mainLayout->addLayout(actionBarLayout);

    QHBoxLayout *fKeyLayout = new QHBoxLayout();
    fKeyLayout->setSpacing(4);

    m_f4Btn = new QPushButton(tr("F4 Editieren"), this);
    m_f5Btn = new QPushButton(tr("F5 Kopieren"), this);
    m_f6Btn = new QPushButton(tr("F6 Verschieben/Umb."), this);
    m_f7Btn = new QPushButton(tr("F7 Verzeichnis"), this);
    m_f8Btn = new QPushButton(tr("F8 Löschen"), this);
    m_f9Btn = new QPushButton(tr("F9 Neue Datei"), this);
    m_f10Btn = new QPushButton(tr("F10 Packen"), this);
    m_f11Btn = new QPushButton(tr("F11 Entpacken"), this);
    m_stopBtn = new QPushButton(tr("Anhalten Alt+H"), this);
    m_stopBtn->setEnabled(false);

    fKeyLayout->addWidget(m_f4Btn);
    fKeyLayout->addWidget(m_f5Btn);
    fKeyLayout->addWidget(m_f6Btn);
    fKeyLayout->addWidget(m_f7Btn);
    fKeyLayout->addWidget(m_f8Btn);
    fKeyLayout->addWidget(m_f9Btn);
    fKeyLayout->addWidget(m_f10Btn);
    fKeyLayout->addWidget(m_f11Btn);
    fKeyLayout->addWidget(m_stopBtn);

    mainLayout->addLayout(fKeyLayout);

    m_terminalWidget = new TerminalWidget(this);
    m_terminalWidget->setVisible(false);
    mainLayout->addWidget(m_terminalWidget);

    QHBoxLayout *progressLayout = new QHBoxLayout();
    progressLayout->setSpacing(8);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);

    m_progressBar->setObjectName("jobProgressBar");

    auto updateProgressStyle = [this](int val)
    {
        bool overText = (val >= 50);
        QString textColor = overText ? "#ffffff" : "#000000";

        m_progressBar->setStyleSheet(QString(
                                         "QProgressBar#jobProgressBar {"
                                         "  border: 1px solid #888888;"
                                         "  border-radius: 3px;"
                                         "  text-align: center;"
                                         "  font-weight: bold;"
                                         "  color: %1;"
                                         "  background-color: #e6e6e6;"
                                         "}"
                                         "QProgressBar#jobProgressBar::chunk {"
                                         "  background-color: #2b7de9;"
                                         "  border-radius: 2px;"
                                         "}")
                                         .arg(textColor));

        QPalette pal = m_progressBar->palette();
        pal.setColor(QPalette::Text, overText ? Qt::white : Qt::black);
        pal.setColor(QPalette::HighlightedText, Qt::white);
        m_progressBar->setPalette(pal);
    };

    connect(m_progressBar, &QProgressBar::valueChanged, this, updateProgressStyle);
    updateProgressStyle(0);

    m_progressBar->setTextVisible(true);

    m_shutdownAfterJobCheck = new QCheckBox(tr("Shutdown nach Job"), this);

    progressLayout->addWidget(m_progressBar, 1);
    progressLayout->addWidget(m_shutdownAfterJobCheck);

    mainLayout->addLayout(progressLayout);

    m_jobStatusLabel = new QLabel(tr("Bereit"), this);
    m_jobStatusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    mainLayout->addWidget(m_jobStatusLabel);

    connect(m_leftPane, &FilePane::activated, this, &MainWindow::onPaneActivated);
    connect(m_rightPane, &FilePane::activated, this, &MainWindow::onPaneActivated);
    connect(m_leftPane, &FilePane::syncOtherRequested, this, &MainWindow::onSyncOtherPane);
    connect(m_rightPane, &FilePane::syncOtherRequested, this, &MainWindow::onSyncOtherPane);
    connect(m_leftPane, &FilePane::deleteRequested, this, &MainWindow::onF8Delete);
    connect(m_rightPane, &FilePane::deleteRequested, this, &MainWindow::onF8Delete);
    connect(m_leftPane, &FilePane::switchPaneRequested, this, &MainWindow::onSwitchPane);
    connect(m_rightPane, &FilePane::switchPaneRequested, this, &MainWindow::onSwitchPane);
    connect(m_leftPane, &FilePane::contextMenuRequested, this, &MainWindow::onPaneContextMenu);
    connect(m_rightPane, &FilePane::contextMenuRequested, this, &MainWindow::onPaneContextMenu);
    connect(m_leftPane, &FilePane::filesDropped, this, &MainWindow::onFilesDropped);
    connect(m_rightPane, &FilePane::filesDropped, this, &MainWindow::onFilesDropped);

    connect(m_terminalWidget, &TerminalWidget::commandFinished, this, [this]()
            {
        m_leftPane->refresh();
        m_rightPane->refresh(); });
    connect(m_leftPane, &FilePane::pathChanged, this, [this](const QString &path)
            {
        if (m_leftIsActive)
        {
            m_terminalWidget->setWorkingDirectory(path);
        } });
    connect(m_rightPane, &FilePane::pathChanged, this, [this](const QString &path)
            {
        if (!m_leftIsActive)
        {
            m_terminalWidget->setWorkingDirectory(path);
        } });

    connect(m_selectAllBtn, &QPushButton::clicked, this, &MainWindow::onSelectAll);
    connect(m_invertSelBtn, &QPushButton::clicked, this, &MainWindow::onInvertSelection);
    connect(m_searchBtn, &QPushButton::clicked, this, &MainWindow::onQuickSearch);
    connect(m_searchEdit, &QLineEdit::returnPressed, this, &MainWindow::onQuickSearch);
    connect(m_trayBtn, &QPushButton::clicked, this, &MainWindow::onMinimizeToTray);

    connect(m_f4Btn, &QPushButton::clicked, this, &MainWindow::onF4Edit);
    connect(m_f5Btn, &QPushButton::clicked, this, &MainWindow::onF5Copy);
    connect(m_f6Btn, &QPushButton::clicked, this, &MainWindow::onF6MoveRename);
    connect(m_f7Btn, &QPushButton::clicked, this, &MainWindow::onF7MkDir);
    connect(m_f8Btn, &QPushButton::clicked, this, &MainWindow::onF8Delete);
    connect(m_f9Btn, &QPushButton::clicked, this, &MainWindow::onF9NewFile);
    connect(m_f10Btn, &QPushButton::clicked, this, &MainWindow::onF10Pack);
    connect(m_f11Btn, &QPushButton::clicked, this, &MainWindow::onF11Unpack);
    connect(m_stopBtn, &QPushButton::clicked, this, &MainWindow::onStopJob);
}

void MainWindow::setupMenus()
{
    QMenu *fileMenu = menuBar()->addMenu(tr("&Datei"));

    menuBar()->setNativeMenuBar(false);

    fileMenu->addAction(tr("F3 Ansehen"), this, &MainWindow::onF3View);
    fileMenu->addAction(tr("F4 Editieren"), this, &MainWindow::onF4Edit);
    fileMenu->addAction(tr("F5 Kopieren"), this, &MainWindow::onF5Copy);
    fileMenu->addAction(tr("F6 Verschieben/Umbenennen"), this, &MainWindow::onF6MoveRename);
    fileMenu->addAction(tr("F7 Neues Verzeichnis"), this, &MainWindow::onF7MkDir);
    fileMenu->addAction(tr("F8 Löschen"), this, &MainWindow::onF8Delete);
    fileMenu->addAction(tr("F9 Neue Datei"), this, &MainWindow::onF9NewFile);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("F10 Packen"), this, &MainWindow::onF10Pack);
    fileMenu->addAction(tr("F11 Entpacken"), this, &MainWindow::onF11Unpack);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("Beenden"), this, &QWidget::close);

    QMenu *selectMenu = menuBar()->addMenu(tr("&Markieren"));
    selectMenu->addAction(tr("Alle auswählen"), this, &MainWindow::onSelectAll);
    selectMenu->addAction(tr("Auswahl umkehren"), this, &MainWindow::onInvertSelection);
    selectMenu->addSeparator();
    QAction *cmpAct = selectMenu->addAction(tr("Verzeichnisse vergleichen"), this, &MainWindow::onCompareDirectories);
    cmpAct->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F2));

    QMenu *cmdMenu = menuBar()->addMenu(tr("&Befehle"));
    cmdMenu->addAction(tr("Dateien suchen..."), this, &MainWindow::onQuickSearch);
    cmdMenu->addAction(tr("Netzlaufwerk / SFTP verbinden..."), this, &MainWindow::onOpenNetworkConnect);
    cmdMenu->addAction(tr("Pfad in Zwischenablage kopieren"), this, &MainWindow::onCopyPathToClipboard);
    cmdMenu->addAction(tr("Eigenschaften..."), this, &MainWindow::onShowProperties);

    QMenu *viewMenu = menuBar()->addMenu(tr("&Ansicht"));
    QActionGroup *themeGroup = new QActionGroup(this);

    m_themeLightAct = viewMenu->addAction(tr("Theme: Hell (Standard)"));
    m_themeLightAct->setCheckable(true);
    themeGroup->addAction(m_themeLightAct);

    m_themeDarkAct = viewMenu->addAction(tr("Theme: Dunkel (Dark Mode)"));
    m_themeDarkAct->setCheckable(true);
    themeGroup->addAction(m_themeDarkAct);
    m_themeClassicAct = viewMenu->addAction(tr("Theme: Klassisch (Blau)"));
    m_themeClassicAct->setCheckable(true);
    themeGroup->addAction(m_themeClassicAct);
    connect(m_themeLightAct, &QAction::triggered, this, [this]()
            { applyTheme("light"); });
    connect(m_themeDarkAct, &QAction::triggered, this, [this]()
            { applyTheme("dark"); });
    connect(m_themeClassicAct, &QAction::triggered, this, [this]()
            { applyTheme("classic"); });

    viewMenu->addSeparator();
    m_toggleTerminalAct = viewMenu->addAction(tr("Integriertes Terminal"), this, &MainWindow::onToggleTerminal);
    m_toggleTerminalAct->setCheckable(true);
    m_toggleTerminalAct->setShortcut(QKeySequence(Qt::Key_F12));
    /*
    viewMenu->addSeparator();
    QMenu *langMenu = viewMenu->addMenu(tr("Language"));
    QActionGroup *langGroup = new QActionGroup(this);
    QSettings settings("LinuxFileCommander", "MainWindow");
    QString currentLang = settings.value("language", "auto").toString();
    struct LangEntry
    {
        QString label;
        QString code;
    };
    const QList<LangEntry> languages = {
        {tr("System Default"), "auto"},
        {"Deutsch", "de"},
        {"English", "en"},
        {"Français", "fr"},
        {"Español", "es"},
        {"Português", "pt"},
        {"עברית (Hebräisch)", "he"},
        {"简体中文 (Mandarin)", "zh_CN"},
        {"日本語 (Japanisch)", "ja"}};

    for (const LangEntry &entry : languages)
    {
        QAction *act = langMenu->addAction(entry.label);
        act->setCheckable(true);
        act->setChecked(currentLang == entry.code);
        langGroup->addAction(act);
        connect(act, &QAction::triggered, this, [this, code = entry.code]()
                { selectLanguage(code); });
    }*/

    QMenu *langMenu = menuBar()->addMenu(tr("Language"));
    QActionGroup *langGroup = new QActionGroup(this);
    QSettings settings("LinuxFileCommander", "MainWindow");
    QString currentLang = settings.value("language", "auto").toString();

    struct LangEntry
    {
        QString label;
        QString code;
    };

    const QList<LangEntry> languages = {
        {tr("System Default"), "auto"},
        {"Deutsch", "de"},
        {"English", "en"},
        {"Français", "fr"},
        {"Español", "es"},
        {"Português", "pt"},
        {"עברית (Hebräisch)", "he"},
        {"简体中文 (Mandarin)", "zh_CN"},
        {"日本語 (Japanisch)", "ja"}};

    for (const LangEntry &entry : languages)
    {
        QAction *act = langMenu->addAction(entry.label);
        act->setCheckable(true);
        act->setChecked(currentLang == entry.code);
        langGroup->addAction(act);
        connect(act, &QAction::triggered, this, [this, code = entry.code]()
                { selectLanguage(code); });
    }

    QMenu *extrasMenu = menuBar()->addMenu(tr("&Extras"));
    extrasMenu->addAction(tr("Fotobetrachter / Diashow..."), this, &MainWindow::onOpenImageViewer);
    extrasMenu->addAction(tr("Videobetrachter..."), this, &MainWindow::onOpenVideoViewer);
    extrasMenu->addAction(tr("Grafikkonvertierung..."), this, &MainWindow::onOpenImageConverter);
    extrasMenu->addAction(tr("Duplikat-Finder..."), this, &MainWindow::onOpenDuplicateFinder);
    extrasMenu->addSeparator();
    extrasMenu->addAction(tr("Shutdown-Timer..."), this, &MainWindow::onOpenShutdownTimer);
    extrasMenu->addAction(tr("Adressverwaltung..."), this, &MainWindow::onOpenAddressBook);
    QMenu *helpMenu = menuBar()->addMenu(tr("&Hilfe"));
    helpMenu->addAction(tr("Über Linux FileCommander"), this, [this]()
                        { QMessageBox::information(this, tr("Über Linux FileCommander"),
                                                   tr("Linux FileCommander (C++17 / Qt 6)\n"
                                                      "Zwei-Fenster-Dateimanager mit Foto- und Videobetrachter,\n"
                                                      "Duplikat-Finder, Grafikkonvertierung und Shutdown-Timer.")); });
}
void MainWindow::setupShortcuts()
{
    new QShortcut(QKeySequence(Qt::Key_F3), this, SLOT(onF3View()));
    new QShortcut(QKeySequence(Qt::Key_F4), this, SLOT(onF4Edit()));
    new QShortcut(QKeySequence(Qt::Key_F5), this, SLOT(onF5Copy()));
    new QShortcut(QKeySequence(Qt::Key_F6), this, SLOT(onF6MoveRename()));
    new QShortcut(QKeySequence(Qt::Key_F7), this, SLOT(onF7MkDir()));
    new QShortcut(QKeySequence(Qt::Key_F8), this, SLOT(onF8Delete()));
    new QShortcut(QKeySequence(Qt::Key_F9), this, SLOT(onF9NewFile()));
    new QShortcut(QKeySequence(Qt::Key_F10), this, SLOT(onF10Pack()));
    new QShortcut(QKeySequence(Qt::Key_F11), this, SLOT(onF11Unpack()));
    new QShortcut(QKeySequence(Qt::ALT | Qt::Key_H), this, SLOT(onStopJob()));
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_A), this, SLOT(onSelectAll()));
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_I), this, SLOT(onInvertSelection()));
}
void MainWindow::setupTrayIcon()
{
    m_trayMenu = new QMenu(this);
    m_trayMenu->addAction(tr("Wiederherstellen"), this, [this]()
                          {
        showNormal();
        raise();
        activateWindow(); });
    m_trayMenu->addAction(tr("Beenden"), this, &QWidget::close);
    m_trayIcon = new QSystemTrayIcon(QIcon(":/appicon.svg"), this);
    m_trayIcon->setContextMenu(m_trayMenu);
    m_trayIcon->setToolTip("Linux FileCommander");
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason)
            {
if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
{
showNormal();
raise();
activateWindow();
} });
}
void MainWindow::loadSettings()
{
    QSettings settings("LinuxFileCommander", "MainWindow");
    restoreGeometry(settings.value("windowGeometry").toByteArray());
    QString leftPath = settings.value("leftPath", QDir::homePath()).toString();
    QString rightPath = settings.value("rightPath", QDir::homePath()).toString();
    m_leftIsActive = settings.value("activePaneIsLeft", true).toBool();
    m_leftPane->navigateTo(QDir(leftPath).exists() ? leftPath : QDir::homePath());
    m_rightPane->navigateTo(QDir(rightPath).exists() ? rightPath : QDir::homePath());
    QString savedTheme = settings.value("theme", "light").toString();
    applyTheme(savedTheme);
}
void MainWindow::saveSettings()
{
    QSettings settings("LinuxFileCommander", "MainWindow");
    settings.setValue("windowGeometry", saveGeometry());
    settings.setValue("leftPath", m_leftPane->currentPath());
    settings.setValue("rightPath", m_rightPane->currentPath());
    settings.setValue("activePaneIsLeft", m_leftIsActive);
    settings.setValue("theme", m_currentTheme);
    settings.sync();
}
void MainWindow::applyTheme(const QString &themeName)
{
    m_currentTheme = themeName;
    if (themeName == "dark")
    {
        qApp->setStyleSheet(
            "QMainWindow, QDialog, QMessageBox { background-color: #1e1e1e; color: #e0e0e0; }"
            "QMenuBar { background-color: #2d2d30; color: #e0e0e0; }"
            "QMenuBar::item:selected { background-color: #3e3e42; }"
            "QMenu { background-color: #252526; color: #e0e0e0; border: 1px solid #3f3f46; }"
            "QMenu::item:selected { background-color: #2b7de9; color: #ffffff; }"
            "QPushButton { background-color: #333337; color: #e0e0e0; border: 1px solid #4d4d50; padding: 4px 8px; border-radius: 3px; }"
            "QPushButton:hover { background-color: #3e3e42; border-color: #2b7de9; }"
            "QPushButton:disabled { background-color: #252526; color: #666666; }"
            "QLineEdit, QComboBox, QTextEdit, QSpinBox { background-color: #2d2d30; color: #e0e0e0; border: 1px solid #3f3f46; padding: 2px; }"
            "QLabel, QCheckBox, QGroupBox { color: #e0e0e0; }"
            "QProgressBar { background-color: #2d2d30; color: #ffffff; border: 1px solid #3f3f46; text-align: center; }"
            "QProgressBar::chunk { background-color: #2b7de9; }");
        if (m_themeDarkAct)
        {
            m_themeDarkAct->setChecked(true);
        }
    }
    else if (themeName == "classic")
    {
        qApp->setStyleSheet(
            "QMainWindow, QDialog { background-color: #d4d0c8; color: #000000; }"
            "QMenuBar { background-color: #d4d0c8; color: #000000; }"
            "QPushButton { background-color: #d4d0c8; color: #000000; border: 2px outset #ffffff; padding: 4px 8px; }"
            "QPushButton:pressed { border: 2px inset #808080; }"
            "QProgressBar { border: 1px solid #808080; text-align: center; }"
            "QProgressBar::chunk { background-color: #0055aa; }");
        if (m_themeClassicAct)
        {
            m_themeClassicAct->setChecked(true);
        }
    }
    else
    {
        qApp->setStyleSheet("");
        if (m_themeLightAct)
        {
            m_themeLightAct->setChecked(true);
        }
    }
    m_leftPane->applyTheme(themeName);
    m_rightPane->applyTheme(themeName);
}
void MainWindow::selectLanguage(const QString &langCode)
{
    QSettings settings("LinuxFileCommander", "MainWindow");
    settings.setValue("language", langCode);
    settings.sync();
    QMessageBox msgBox(this);
    msgBox.setIcon(QMessageBox::Question);
    msgBox.setWindowTitle(tr("Language changed"));
    msgBox.setText(tr("The language setting has been saved.\nRestart Linux FileCommander now to apply the new language?"));
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    msgBox.setDefaultButton(QMessageBox::Yes);
    if (QAbstractButton *yesBtn = msgBox.button(QMessageBox::Yes))
    {
        yesBtn->setFocus();
    }
    if (msgBox.exec() == QMessageBox::Yes)
    {
        saveSettings();
        QStringList args = QCoreApplication::arguments();
        if (!args.isEmpty())
        {
            args.removeFirst();
        }
        QProcess::startDetached(QCoreApplication::applicationFilePath(), args);
        QCoreApplication::quit();
    }
}
void MainWindow::onToggleTerminal()
{
    bool showTerm = !m_terminalWidget->isVisible();
    m_terminalWidget->setVisible(showTerm);
    if (m_toggleTerminalAct)
    {
        m_toggleTerminalAct->setChecked(showTerm);
    }
    if (showTerm)
    {
        m_terminalWidget->setWorkingDirectory(activePane()->currentPath());
        m_terminalWidget->focusInput();
    }
    else
    {
        activePane()->focusFileList();
    }
}
FilePane *MainWindow::activePane() const
{
    return m_leftIsActive ? m_leftPane : m_rightPane;
}
FilePane *MainWindow::inactivePane() const
{
    return m_leftIsActive ? m_rightPane : m_leftPane;
}
void MainWindow::onPaneActivated(FilePane *pane)
{
    m_leftIsActive = (pane == m_leftPane);
    m_leftPane->setActive(m_leftIsActive);
    m_rightPane->setActive(!m_leftIsActive);
    if (m_terminalWidget)
    {
        m_terminalWidget->setWorkingDirectory(pane->currentPath());
    }
}
void MainWindow::onSyncOtherPane(const QString &path)
{
    inactivePane()->navigateTo(path);
}
void MainWindow::onSwitchPane()
{
    FilePane *target = inactivePane();
    onPaneActivated(target);
    target->focusFileList();
}
void MainWindow::onPaneContextMenu(FilePane *pane, const QPoint &globalPos)
{
    onPaneActivated(pane);
    QMenu menu(this);
    menu.addAction(tr("F3 Ansehen"), this, &MainWindow::onF3View);
    menu.addAction(tr("F4 Editieren"), this, &MainWindow::onF4Edit);
    menu.addSeparator();
    menu.addAction(tr("F5 Kopieren"), this, &MainWindow::onF5Copy);
    menu.addAction(tr("F6 Verschieben/Umbenennen"), this, &MainWindow::onF6MoveRename);
    menu.addAction(tr("F8 Löschen"), this, &MainWindow::onF8Delete);
    menu.addSeparator();
    menu.addAction(tr("F10 Packen"), this, &MainWindow::onF10Pack);
    menu.addAction(tr("F11 Entpacken"), this, &MainWindow::onF11Unpack);
    menu.addSeparator();
    menu.addAction(tr("Neues Verzeichnis"), this, &MainWindow::onF7MkDir);
    menu.addAction(tr("Neue Datei"), this, &MainWindow::onF9NewFile);
    menu.addSeparator();
    QMenu *extrasMenu = menu.addMenu(tr("Extras"));
    extrasMenu->addAction(tr("Fotobetrachter"), this, &MainWindow::onOpenImageViewer);
    extrasMenu->addAction(tr("Videobetrachter"), this, &MainWindow::onOpenVideoViewer);
    extrasMenu->addAction(tr("Grafikkonvertierung"), this, &MainWindow::onOpenImageConverter);
    extrasMenu->addAction(tr("Duplikat-Finder"), this, &MainWindow::onOpenDuplicateFinder);
    extrasMenu->addSeparator();
    extrasMenu->addAction(tr("Adressbuch"), this, &MainWindow::onOpenAddressBook);
    extrasMenu->addAction(tr("Netzlaufwerk verbinden..."), this, &MainWindow::onOpenNetworkConnect);
    extrasMenu->addAction(tr("Shutdown-Timer"), this, &MainWindow::onOpenShutdownTimer);

    menu.addSeparator();
    menu.addAction(tr("Pfad in Zwischenablage kopieren"), this, &MainWindow::onCopyPathToClipboard);
    menu.addAction(tr("Eigenschaften..."), this, &MainWindow::onShowProperties);

    menu.exec(globalPos);
}
void MainWindow::setJobRunningState(bool running)
{
    m_jobRunning.store(running);
    m_leftPane->setControlsEnabled(!running);
    m_rightPane->setControlsEnabled(!running);
    m_f4Btn->setEnabled(!running);
    m_f5Btn->setEnabled(!running);
    m_f6Btn->setEnabled(!running);
    m_f7Btn->setEnabled(!running);
    m_f8Btn->setEnabled(!running);
    m_f9Btn->setEnabled(!running);
    m_f10Btn->setEnabled(!running);
    m_f11Btn->setEnabled(!running);
    m_stopBtn->setEnabled(running);
}
bool MainWindow::isArchiveFile(const QString &filePath) const
{
    QString lower = filePath.toLower();
    return lower.endsWith(".zip") || lower.endsWith(".tar.gz") ||
           lower.endsWith(".tgz") || lower.endsWith(".tar") || lower.endsWith(".7z");
}
void MainWindow::finishJobAndRefresh(bool success, bool cancelled, const QString &title, const QString &errorMsg)
{
    setJobRunningState(false);
    m_leftPane->refresh();
    m_rightPane->refresh();
    m_progressBar->setValue(0);

    if (cancelled)
    {
        m_jobStatusLabel->setText(tr("Vorgang angehalten."));
        return;
    }

    if (!success)
    {
        m_jobStatusLabel->setText(tr("Fehler aufgetreten."));
        QMessageBox::critical(this, title, errorMsg);
        return;
    }

    m_jobStatusLabel->setText(tr("Fertig."));

    if (m_shutdownAfterJobCheck->isChecked())
    {
        QProcess::startDetached("systemctl", {"poweroff"});
    }
}

OverwriteAction MainWindow::askOverwriteAction(const QString &targetFilePath)
{
    QFileInfo info(targetFilePath);

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Datei existiert bereits"));
    dlg.setModal(true);

    QVBoxLayout *mainLayout = new QVBoxLayout(&dlg);
    mainLayout->setSpacing(12);

    QHBoxLayout *topLayout = new QHBoxLayout();
    topLayout->setSpacing(12);

    QLabel *iconLabel = new QLabel(&dlg);
    QIcon qIcon = style()->standardIcon(QStyle::SP_MessageBoxQuestion);
    iconLabel->setPixmap(qIcon.pixmap(36, 36));
    iconLabel->setAlignment(Qt::AlignTop);

    QLabel *textLabel = new QLabel(
        tr("Die Zieldatei existiert bereits:\n%1\n\nGröße: %2 Bytes | Geändert: %3\n\nWie möchtest du fortfahren?")
            .arg(info.fileName())
            .arg(info.size())
            .arg(info.lastModified().toString("dd.MM.yyyy HH:mm:ss")),
        &dlg);
    textLabel->setWordWrap(true);

    topLayout->addWidget(iconLabel);
    topLayout->addWidget(textLabel, 1);
    mainLayout->addLayout(topLayout);

    QGridLayout *btnGrid = new QGridLayout();
    btnGrid->setHorizontalSpacing(8);
    btnGrid->setVerticalSpacing(6);

    QPushButton *btnOverwrite = new QPushButton(tr("Überschreiben"), &dlg);
    QPushButton *btnOverwriteAll = new QPushButton(tr("Alle überschreiben"), &dlg);
    QPushButton *btnSkip = new QPushButton(tr("Überspringen"), &dlg);
    QPushButton *btnSkipAll = new QPushButton(tr("Alle überspringen"), &dlg);
    QPushButton *btnRename = new QPushButton(tr("Umbenennen"), &dlg);
    QPushButton *btnRenameAll = new QPushButton(tr("Alle umbenennen"), &dlg);
    QPushButton *btnCancel = new QPushButton(tr("Abbrechen"), &dlg);

    btnOverwrite->setDefault(true);

    // Zeile 0: Einzelaktionen
    btnGrid->addWidget(btnOverwrite, 0, 0);
    btnGrid->addWidget(btnSkip, 0, 1);
    btnGrid->addWidget(btnRename, 0, 2);

    // Zeile 1: Alle-Aktionen + Abbrechen rechts daneben auf gleicher Höhe
    btnGrid->addWidget(btnOverwriteAll, 1, 0);
    btnGrid->addWidget(btnSkipAll, 1, 1);
    btnGrid->addWidget(btnRenameAll, 1, 2);
    btnGrid->addWidget(btnCancel, 1, 3);

    mainLayout->addLayout(btnGrid);

    OverwriteAction result = OverwriteAction::Cancel;

    connect(btnOverwrite, &QPushButton::clicked, &dlg, [&]()
            {
        result = OverwriteAction::Overwrite;
        dlg.accept(); });
    connect(btnOverwriteAll, &QPushButton::clicked, &dlg, [&]()
            {
        result = OverwriteAction::OverwriteAll;
        dlg.accept(); });
    connect(btnSkip, &QPushButton::clicked, &dlg, [&]()
            {
        result = OverwriteAction::Skip;
        dlg.accept(); });
    connect(btnSkipAll, &QPushButton::clicked, &dlg, [&]()
            {
        result = OverwriteAction::SkipAll;
        dlg.accept(); });
    connect(btnRename, &QPushButton::clicked, &dlg, [&]()
            {
        result = OverwriteAction::Rename;
        dlg.accept(); });
    connect(btnRenameAll, &QPushButton::clicked, &dlg, [&]()
            {
        result = OverwriteAction::RenameAll;
        dlg.accept(); });
    connect(btnCancel, &QPushButton::clicked, &dlg, [&]()
            {
        result = OverwriteAction::Cancel;
        dlg.reject(); });

    dlg.exec();
    return result;
}

void MainWindow::onF3View()
{
    QString currentPath = activePane()->currentItemPath();
    if (currentPath.isEmpty())
    {
        return;
    }
    QFileInfo info(currentPath);
    if (info.isDir())
    {
        activePane()->navigateTo(currentPath);
        return;
    }
    if (MediaDetector::isImage(currentPath))
    {
        QStringList selected = activePane()->selectedPaths();
        if (selected.isEmpty())
        {
            selected.append(currentPath);
        }
        ImageViewerDialog dlg(selected, this);
        dlg.exec();
        return;
    }
    if (MediaDetector::isVideo(currentPath))
    {

        QStringList selected = activePane()->selectedPaths();
        if (selected.isEmpty())
        {
            selected.append(currentPath);
        }
        ImageViewerDialog dlg(selected, this);
        dlg.exec();
        activePane()->refresh();
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(currentPath));
}
void MainWindow::onF4Edit()
{
    QString currentPath = activePane()->currentItemPath();
    if (currentPath.isEmpty() || QFileInfo(currentPath).isDir())
    {
        return;
    }
    if (!QProcess::startDetached("xed", {currentPath}))
    {
        QDesktopServices::openUrl(QUrl::fromLocalFile(currentPath));
    }
}
void MainWindow::onF5Copy()
{
    if (m_jobRunning.load())
    {
        return;
    }
    QStringList selected = activePane()->selectedPaths();
    if (selected.isEmpty())
    {
        QMessageBox::information(this, tr("Kopieren"), tr("Bitte markiere mindestens ein Element zum Kopieren."));
        return;
    }
    QString targetDir = inactivePane()->currentPath();
    if (QFileInfo(selected.first()).absolutePath() == QDir(targetDir).absolutePath())
    {
        QMessageBox::warning(this, tr("Kopieren"), tr("Quell- und Zielverzeichnis sind identisch."));
        return;
    }
    QMessageBox msgBox(this);
    msgBox.setIcon(QMessageBox::Question);
    msgBox.setWindowTitle(tr("Kopieren bestätigen"));
    msgBox.setText(tr("%1 markierte(s) Element(e) nach\n'%2'\nkopieren?").arg(selected.size()).arg(targetDir));
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    msgBox.setDefaultButton(QMessageBox::Yes);
    if (QAbstractButton *yesBtn = msgBox.button(QMessageBox::Yes))
    {
        yesBtn->setFocus();
    }
    if (msgBox.exec() != QMessageBox::Yes)
    {
        return;
    }
    m_cancelRequested.store(false);
    setJobRunningState(true);
    m_progressBar->setValue(0);
    m_jobStatusLabel->setText(tr("Kopiervorgang läuft..."));
    std::thread([this, selected, targetDir]()
                {
        FileJobCallbacks callbacks;
        callbacks.isCancelled = [this]()
        {
            return m_cancelRequested.load();
        };

        callbacks.onAskOverwrite = [this](const QString &targetFilePath) -> OverwriteAction
        {
            OverwriteAction action = OverwriteAction::Cancel;
            QMetaObject::invokeMethod(
                this,
                [this, targetFilePath, &action]()
                {
                    action = askOverwriteAction(targetFilePath);
                },
                Qt::BlockingQueuedConnection);
            return action;
        };
        callbacks.onProgress = [this](int percent, const QString &currentFile)
        {
            QMetaObject::invokeMethod(this, [this, percent, currentFile]()
                                      {            
                                        m_progressBar->setValue(percent);
                                        m_jobStatusLabel->setText(tr("Kopiere: %1").arg(currentFile)); }, Qt::QueuedConnection);
        };

        FileJobResult result = FileWorker::copyItems(selected, targetDir, callbacks);

        QMetaObject::invokeMethod(this, [this, result]()
                                  { finishJobAndRefresh(result.success, result.cancelled, tr("Fehler beim Kopieren"), result.errorMessage); }, Qt::QueuedConnection); })
        .detach();
}
void MainWindow::onF6MoveRename()
{
    if (m_jobRunning.load())
    {
        return;
    }

    QStringList selected = activePane()->selectedPaths();
    if (selected.isEmpty())
    {
        QMessageBox::information(this, tr("Verschieben / Umbenennen"),
                                 tr("Bitte markiere mindestens ein Element."));
        return;
    }

    if (selected.size() == 1 && activePane()->currentPath() == inactivePane()->currentPath())
    {
        QFileInfo info(selected.first());
        bool ok = false;
        QString newName = QInputDialog::getText(
            this, "Umbenennen", "Neuer Name:", QLineEdit::Normal, info.fileName(), &ok);

        if (ok && !newName.trimmed().isEmpty() && newName != info.fileName())
        {
            QString newPath = info.dir().filePath(newName.trimmed());
            if (QFile::rename(selected.first(), newPath))
            {
                activePane()->refresh();
                activePane()->selectFileByName(newName.trimmed());
            }
            else
            {
                QMessageBox::warning(this, tr("Fehler"), tr("Umbenennen fehlgeschlagen."));
            }
        }
        return;
    }

    QString targetDir = inactivePane()->currentPath();
    if (activePane()->currentPath() == targetDir)
    {
        QMessageBox::warning(this, tr("Verschieben"), tr("Quell- und Zielverzeichnis sind identisch."));
        return;
    }

    QMessageBox::StandardButton reply = QMessageBox::question(
        this, tr("Verschieben bestätigen"),
        QString(tr("%1 markierte(s) Element(e) nach\n'%2'\nverschieben?")).arg(selected.size()).arg(targetDir),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);

    if (reply != QMessageBox::Yes)
    {
        return;
    }

    m_cancelRequested.store(false);
    setJobRunningState(true);
    m_progressBar->setValue(0);
    m_jobStatusLabel->setText(tr("Verschiebevorgang läuft..."));

    std::thread([this, selected, targetDir]()
                {
        FileJobCallbacks callbacks;
        callbacks.isCancelled = [this]()
        {
            return m_cancelRequested.load();
        };
        callbacks.onAskOverwrite = [this](const QString &targetFilePath) -> OverwriteAction
        {
            OverwriteAction action = OverwriteAction::Cancel;
            QMetaObject::invokeMethod(
                this,
                [this, targetFilePath, &action]()
                {
                    action = askOverwriteAction(targetFilePath);
                },
                Qt::BlockingQueuedConnection);
            return action;
        };
        callbacks.onProgress = [this](int percent, const QString& currentFile)
        {
            QMetaObject::invokeMethod(this, [this, percent, currentFile]()
            {
                m_progressBar->setValue(percent);
                m_jobStatusLabel->setText(QString(tr("Verschiebe: %1")).arg(currentFile));
            }, Qt::QueuedConnection);
        };

        FileJobResult result = FileWorker::moveItems(selected, targetDir, callbacks);

        QMetaObject::invokeMethod(this, [this, result]()
        {
            finishJobAndRefresh(result.success, result.cancelled, "Fehler beim Verschieben", result.errorMessage);
        }, Qt::QueuedConnection); })
        .detach();
}

void MainWindow::onF7MkDir()
{
    if (m_jobRunning.load())
    {
        return;
    }
    bool ok = false;
    QString dirName = QInputDialog::getText(this, tr("Neues Verzeichnis"), tr("Verzeichnisname:"),
                                            QLineEdit::Normal, "", &ok);
    if (!ok || dirName.trimmed().isEmpty())
    {
        return;
    }
    QDir currentDir(activePane()->currentPath());
    if (currentDir.mkdir(dirName.trimmed()))
    {
        activePane()->refresh();
        activePane()->selectAndScrollTo(dirName.trimmed());
    }
    else
    {
        QMessageBox::critical(this, tr("Fehler"), tr("Verzeichnis konnte nicht erstellt werden."));
    }
}
void MainWindow::onF8Delete()
{
    if (m_jobRunning.load())
    {
        return;
    }

    QStringList selected = activePane()->selectedPaths();
    if (selected.isEmpty())
    {
        QMessageBox::information(this, tr("Löschen"), tr("Bitte markiere mindestens ein Element zum Löschen."));
        return;
    }

    QMessageBox::StandardButton reply = QMessageBox::warning(
        this, tr("Löschen bestätigen"),
        QString(tr("Sollen %1 markierte(s) Element(e) wirklich dauerhaft gelöscht werden?")).arg(selected.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);

    if (reply != QMessageBox::Yes)
    {
        return;
    }

    m_cancelRequested.store(false);
    setJobRunningState(true);
    m_progressBar->setValue(0);
    m_jobStatusLabel->setText(tr("Löschvorgang läuft..."));

    std::thread([this, selected]()
                {
        FileJobCallbacks callbacks;
        callbacks.isCancelled = [this]()
        {
            return m_cancelRequested.load();
        };
        callbacks.onProgress = [this](int percent, const QString& currentFile)
        {
            QMetaObject::invokeMethod(this, [this, percent, currentFile]()
            {
                m_progressBar->setValue(percent);
                m_jobStatusLabel->setText(QString(tr("Lösche: %1")).arg(currentFile));
            }, Qt::QueuedConnection);
        };

        FileJobResult result = FileWorker::deleteItems(selected, callbacks);

        QMetaObject::invokeMethod(this, [this, result]()
        {
            finishJobAndRefresh(result.success, result.cancelled, tr("Fehler beim Löschen"), result.errorMessage);
        }, Qt::QueuedConnection); })
        .detach();
}
void MainWindow::onF9NewFile()
{
    if (m_jobRunning.load())
    {
        return;
    }
    bool ok = false;
    QString fileName = QInputDialog::getText(this, tr("Neue Datei"), tr("Dateiname:"),
                                             QLineEdit::Normal, "neu.txt", &ok);
    if (!ok || fileName.trimmed().isEmpty())
    {
        return;
    }
    QString fullPath = QDir(activePane()->currentPath()).filePath(fileName.trimmed());
    if (QFileInfo::exists(fullPath))
    {
        QMessageBox::warning(this, tr("Hinweis"), tr("Diese Datei existiert bereits."));
        return;
    }
    QFile file(fullPath);
    if (file.open(QIODevice::WriteOnly))
    {
        file.close();
        activePane()->refresh();
        activePane()->selectAndScrollTo(fileName.trimmed());
    }
    else
    {
        QMessageBox::critical(this, tr("Fehler"), tr("Datei konnte nicht erstellt werden."));
    }
}
void MainWindow::onF10Pack()
{
    if (m_jobRunning.load())
    {
        return;
    }

    QStringList selected = activePane()->selectedPaths();
    if (selected.isEmpty())
    {
        QMessageBox::information(this, tr("Packen"), tr("Bitte markiere mindestens eine Datei oder einen Ordner."));
        return;
    }

    QFileInfo firstInfo(selected.first());
    QString defaultArchive = firstInfo.completeBaseName() + ".zip";

    bool ok = false;
    QString archiveName = QInputDialog::getText(
        this, tr("Archiv erstellen"),
        tr("Archivname im Zielverzeichnis (.zip oder .tar.gz):"),
        QLineEdit::Normal, defaultArchive, &ok);

    if (!ok || archiveName.trimmed().isEmpty())
    {
        return;
    }

    QString trimmed = archiveName.trimmed();
    bool useTarGz = trimmed.endsWith(".tar.gz", Qt::CaseInsensitive) ||
                    trimmed.endsWith(".tgz", Qt::CaseInsensitive);

    if (!useTarGz && !trimmed.endsWith(".zip", Qt::CaseInsensitive))
    {
        trimmed += ".zip";
    }

    QString archivePath = QDir(inactivePane()->currentPath()).filePath(trimmed);

    m_cancelRequested.store(false);
    setJobRunningState(true);
    m_progressBar->setValue(0);
    m_jobStatusLabel->setText(tr("Erstelle Archiv..."));

    std::thread([this, selected, archivePath, useTarGz]()
                {
        FileJobCallbacks callbacks;
        callbacks.isCancelled = [this]()
        {
            return m_cancelRequested.load();
        };
        callbacks.onProgress = [this](int percent, const QString& currentFile)
        {
            QMetaObject::invokeMethod(this, [this, percent, currentFile]()
            {
                m_progressBar->setValue(percent);
                m_jobStatusLabel->setText(QString(tr("Packe: %1")).arg(currentFile));
            }, Qt::QueuedConnection);
        };

        FileJobResult result = FileWorker::packArchive(selected, archivePath, useTarGz, callbacks);

        QMetaObject::invokeMethod(this, [this, result]()
        {
            finishJobAndRefresh(result.success, result.cancelled, tr("Fehler beim Packen"), result.errorMessage);
        }, Qt::QueuedConnection); })
        .detach();
}
void MainWindow::onF11Unpack()
{
    if (m_jobRunning.load())
    {
        return;
    }

    QStringList selected = activePane()->selectedPaths();
    if (selected.size() != 1 || !isArchiveFile(selected.first()))
    {
        QMessageBox::information(this, tr("Entpacken"),
                                 tr("Bitte wähle genau eine Archivdatei (.zip, .tar.gz, .tar, .7z) aus."));
        return;
    }

    QString archivePath = selected.first();
    QFileInfo info(archivePath);
    QString targetDir = inactivePane()->currentPath();

    QMessageBox msgBox(this);
    msgBox.setWindowTitle(tr("Archiv entpacken"));
    msgBox.setText(QString(tr("Archiv '%1' nach '%2' entpacken?")).arg(info.fileName(), targetDir));
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);

    if (QAbstractButton *yesBtn = msgBox.button(QMessageBox::Yes))
    {
        yesBtn->setFocus();
    }

    if (msgBox.exec() != QMessageBox::Yes)
    {
        return;
    }

    m_cancelRequested.store(false);
    setJobRunningState(true);
    m_progressBar->setValue(0);
    m_jobStatusLabel->setText(tr("Entpacke Archiv..."));

    std::thread([this, archivePath, targetDir]()
                {
        FileJobCallbacks callbacks;
        callbacks.isCancelled = [this]()
        {
            return m_cancelRequested.load();
        };
        callbacks.onAskOverwrite = [this](const QString &targetFilePath) -> OverwriteAction
        {
            OverwriteAction action = OverwriteAction::Cancel;
            QMetaObject::invokeMethod(
                this,
                [this, targetFilePath, &action]()
                {
                    action = askOverwriteAction(targetFilePath);
                },
                Qt::BlockingQueuedConnection);
            return action;
        };
        callbacks.onProgress = [this](int percent, const QString& currentFile)
        {
            QMetaObject::invokeMethod(this, [this, percent, currentFile]()
            {
                m_progressBar->setValue(percent);
                m_jobStatusLabel->setText(QString(tr("Entpacke: %1")).arg(currentFile));
            }, Qt::QueuedConnection);
        };

        FileJobResult result = FileWorker::unpackArchive(archivePath, targetDir, callbacks);

        QMetaObject::invokeMethod(this, [this, result]()
        {
            finishJobAndRefresh(result.success, result.cancelled, tr("Fehler beim Entpacken"), result.errorMessage);
        }, Qt::QueuedConnection); })
        .detach();
}
void MainWindow::onStopJob()
{
    if (m_jobRunning.load())
    {
        m_cancelRequested.store(true);
        m_jobStatusLabel->setText(tr("Abbruch angefordert..."));
    }
}
void MainWindow::onFilesDropped(const QStringList &sourcePaths, const QString &targetDir, bool moveFiles)
{
    if (m_jobRunning.load() || sourcePaths.isEmpty())
    {
        return;
    }

    if (QFileInfo(sourcePaths.first()).absolutePath() == QDir(targetDir).absolutePath())
    {
        QMessageBox::warning(this, tr("Drag & Drop"), tr("Quell- und Zielverzeichnis sind identisch."));
        return;
    }

    QString actionWord = moveFiles ? tr("verschieben") : tr("kopieren");
    QMessageBox::StandardButton reply = QMessageBox::question(
        this, moveFiles ? tr("Verschieben bestätigen") : tr("Kopieren bestätigen"),
        QString("%1 Element(e) nach\n'%2'\n%3?").arg(sourcePaths.size()).arg(targetDir, actionWord),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);

    if (reply != QMessageBox::Yes)
    {
        return;
    }

    m_cancelRequested.store(false);
    setJobRunningState(true);
    m_progressBar->setValue(0);
    m_jobStatusLabel->setText(moveFiles ? tr("Verschiebevorgang läuft...") : tr("Kopiervorgang läuft..."));

    std::thread([this, sourcePaths, targetDir, moveFiles]()
                {
        FileJobCallbacks callbacks;
        callbacks.isCancelled = [this]()
        {
            return m_cancelRequested.load();
        };
        callbacks.onAskOverwrite = [this](const QString &targetFilePath) -> OverwriteAction
        {
            OverwriteAction action = OverwriteAction::Cancel;
            QMetaObject::invokeMethod(
                this,
                [this, targetFilePath, &action]()
                {
                    action = askOverwriteAction(targetFilePath);
                },
                Qt::BlockingQueuedConnection);
            return action;
        };
        callbacks.onProgress = [this, moveFiles](int percent, const QString& currentFile)
        {
            QMetaObject::invokeMethod(this, [this, percent, currentFile, moveFiles]()
            {
                m_progressBar->setValue(percent);
                m_jobStatusLabel->setText(QString("%1: %2").arg(moveFiles ? tr("Verschiebe") : tr("Kopiere"), currentFile));
            }, Qt::QueuedConnection);
        };

        FileJobResult result = moveFiles
            ? FileWorker::moveItems(sourcePaths, targetDir, callbacks)
            : FileWorker::copyItems(sourcePaths, targetDir, callbacks);

        QMetaObject::invokeMethod(this, [this, result, moveFiles]()
        {
            finishJobAndRefresh(result.success, result.cancelled,
                                moveFiles ? tr("Fehler beim Verschieben") : tr("Fehler beim Kopieren"),
                                result.errorMessage);
        }, Qt::QueuedConnection); })
        .detach();
}
void MainWindow::onCopyPathToClipboard()
{
    QString path = activePane()->currentItemPath();
    if (path.isEmpty())
    {
        path = activePane()->currentPath();
    }
    QApplication::clipboard()->setText(path);
    m_jobStatusLabel->setText(tr("Pfad kopiert: %1").arg(path));
}
void MainWindow::onShowProperties()
{
    FilePane *pane = activePane();
    if (!pane)
    {
        return;
    }

    QStringList paths = pane->selectedPaths();
    QString path = !paths.isEmpty() ? paths.first() : pane->currentItemPath();
    if (path.isEmpty())
    {
        path = pane->currentPath();
    }

    QFileInfo info(path);
    if (!info.exists() && !info.isSymLink())
    {
        return;
    }

    QString typeStr = info.isSymLink()
                          ? tr("Symbolischer Link")
                          : (info.isDir() ? tr("Verzeichnis") : tr("Datei"));

    qint64 totalSize = info.size();
    int fileCount = 0;
    int dirCount = 0;
    QString sizeText;

    if (info.isDir() && !info.isSymLink())
    {
        // typeText = tr("Verzeichnis");
        qint64 totalSize = 0;
        int fileCount = 0;
        int dirCount = 0;

        QDirIterator it(path,
                        QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);

        while (it.hasNext())
        {
            it.next();
            const QFileInfo entry = it.fileInfo();
            if (entry.isSymLink())
            {
                fileCount++;
            }
            else if (entry.isDir())
            {
                dirCount++;
            }
            else if (entry.isFile())
            {
                fileCount++;
                totalSize += entry.size();
            }
        }

        sizeText = tr("%1 (%2 Dateien, %3 Unterordner)")
                       .arg(formatReadableSize(totalSize))
                       .arg(fileCount)
                       .arg(dirCount);
    }
    else
    {

        sizeText = formatReadableSize(info.size());
    }

    QString ownerText = info.owner();
    if (ownerText.isEmpty())
    {
        ownerText = QString::number(info.ownerId());
    }

    QString msg = tr("Name: %1\nTyp: %2\nPfad: %3\nGröße: %4\nGeändert: %5\nBesitzer: %6")
                      .arg(info.fileName().isEmpty() ? info.absoluteFilePath() : info.fileName())
                      .arg(typeStr)
                      .arg(info.absoluteFilePath())
                      .arg(sizeText)
                      .arg(info.lastModified().toString("dd.MM.yyyy HH:mm:ss"))
                      .arg(ownerText);

    QMessageBox::information(this, tr("Eigenschaften"), msg);
}

void MainWindow::onSelectAll()
{
    activePane()->selectAll();
}
void MainWindow::onInvertSelection()
{
    activePane()->invertSelection();
}
void MainWindow::onCompareDirectories()
{
    QDir leftDir(m_leftPane->currentPath());
    QDir rightDir(m_rightPane->currentPath());
    const QFileInfoList leftFiles = leftDir.entryInfoList(QDir::Files | QDir::Hidden);
    const QFileInfoList rightFiles = rightDir.entryInfoList(QDir::Files | QDir::Hidden);
    QMap<QString, QFileInfo> rightMap;
    for (const QFileInfo &ri : rightFiles)
    {
        rightMap.insert(ri.fileName(), ri);
    }
    QMap<QString, QFileInfo> leftMap;
    for (const QFileInfo &li : leftFiles)
    {
        leftMap.insert(li.fileName(), li);
    }
    m_leftPane->clearAllSelections();
    m_rightPane->clearAllSelections();
    int diffCount = 0;
    for (const QFileInfo &li : leftFiles)
    {
        if (!rightMap.contains(li.fileName()))
        {
            m_leftPane->selectFileByName(li.fileName());
            diffCount++;
        }
        else
        {
            const QFileInfo &ri = rightMap[li.fileName()];
            if (li.size() != ri.size() || li.lastModified() > ri.lastModified())
            {
                m_leftPane->selectFileByName(li.fileName());
                diffCount++;
            }
        }
    }
    for (const QFileInfo &ri : rightFiles)
    {
        if (!leftMap.contains(ri.fileName()))
        {
            m_rightPane->selectFileByName(ri.fileName());
            diffCount++;
        }
        else
        {
            const QFileInfo &li = leftMap[ri.fileName()];
            if (ri.size() != li.size() || ri.lastModified() > li.lastModified())
            {
                m_rightPane->selectFileByName(ri.fileName());
                diffCount++;
            }
        }
    }
    if (diffCount == 0)
    {
        QMessageBox::information(this, tr("Verzeichnisse vergleichen"), tr("Keine Unterschiede gefunden."));
    }
    else
    {
        m_jobStatusLabel->setText(tr("Verzeichnisvergleich: %1 unterschiedliche Datei(en) markiert.").arg(diffCount));
    }
}
void MainWindow::onQuickSearch()
{
    SearchDialog dlg(activePane()->currentPath(), m_searchEdit->text().trimmed(), this);
    if (dlg.exec() == QDialog::Accepted)
    {
        QString foundPath = dlg.selectedFilePath();
        if (!foundPath.isEmpty())
        {
            QFileInfo info(foundPath);
            activePane()->navigateTo(info.absolutePath());
            activePane()->selectAndScrollTo(info.fileName());
        }
    }
}
void MainWindow::onMinimizeToTray()
{
    m_trayIcon->show();
    hide();
}
void MainWindow::onOpenImageViewer()
{
    FilePane *pane = m_leftIsActive ? m_leftPane : m_rightPane;
    QStringList selected = pane ? pane->selectedPaths() : QStringList();
    if (selected.isEmpty() && pane)
    {
        selected.append(pane->currentPath()); // Fallback: aktueller Ordner, falls nichts markiert ist
    }
    ImageViewerDialog dlg(selected, this);
    dlg.exec();
}
void MainWindow::onOpenVideoViewer()
{
    FilePane *pane = m_leftIsActive ? m_leftPane : m_rightPane;
    QStringList selected = pane ? pane->selectedPaths() : QStringList();
    if (selected.isEmpty() && pane)
    {
        selected.append(pane->currentPath()); // Fallback: aktueller Ordner, falls nichts markiert ist
    }
    VideoViewerDialog dlg(selected, this);
    dlg.exec();
}
void MainWindow::onOpenImageConverter()
{
    ImageConverterDialog dlg(activePane()->currentPath(), inactivePane()->currentPath(), this);
    dlg.exec();
    inactivePane()->refresh();
}
void MainWindow::onOpenDuplicateFinder()
{
    DuplicateFinderDialog dlg(activePane()->currentPath(), this);
    dlg.exec();
    activePane()->refresh();
}
void MainWindow::onOpenShutdownTimer()
{
    ShutdownTimerDialog dlg(this);
    dlg.exec();
}
void MainWindow::onOpenAddressBook()
{
    AddressBookDialog dlg(this);
    dlg.exec();
}
void MainWindow::onOpenNetworkConnect()
{
    if (m_jobRunning.load())
    {
        return;
    }
    NetworkConnectDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted)
    {
        QString localPath = dlg.connectedLocalPath();
        if (!localPath.isEmpty() && QDir(localPath).exists())
        {
            activePane()->navigateTo(localPath);
        }
    }
}

QString MainWindow::formatReadableSize(qint64 bytes)
{
    QLocale loc;
    QString exactBytes = loc.toString(bytes) + " Bytes";

    if (bytes < 1024)
    {
        return exactBytes;
    }

    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    const double gb = mb * 1024.0;
    const double tb = gb * 1024.0;

    QString human;
    if (bytes >= static_cast<qint64>(tb))
    {
        human = QString("%1 TB").arg(loc.toString(bytes / tb, 'f', 2));
    }
    else if (bytes >= static_cast<qint64>(gb))
    {
        human = QString("%1 GB").arg(loc.toString(bytes / gb, 'f', 2));
    }
    else if (bytes >= static_cast<qint64>(mb))
    {
        human = QString("%1 MB").arg(loc.toString(bytes / mb, 'f', 2));
    }
    else
    {
        human = QString("%1 kB").arg(loc.toString(bytes / kb, 'f', 2));
    }

    return QString("%1 (%2)").arg(human, exactBytes);
}
