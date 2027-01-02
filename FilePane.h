#pragma once

#include <QComboBox>
#include <QEvent>
#include <QFileDevice>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPoint>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QWidget>
#include <QProgressBar>

class FileTreeItem : public QTreeWidgetItem
{
public:
    using QTreeWidgetItem::QTreeWidgetItem;

    bool operator<(const QTreeWidgetItem &other) const override;
};

class FilePane : public QWidget
{
    Q_OBJECT

public:
    explicit FilePane(bool isLeftPane, QWidget *parent = nullptr);

    QString currentPath() const;
    void navigateTo(const QString &path);
    void navigateUp();
    void refresh();

    QStringList selectedPaths() const;
    QString currentItemPath() const;

    void selectAll();
    void invertSelection();
    void clearAllSelections();
    void selectFileByName(const QString &fileName);
    void selectAndScrollTo(const QString &fileName);
    void startInlineRename();

    void setActive(bool active);
    void setControlsEnabled(bool enabled);
    void focusFileList();
    void applyTheme(const QString &themeName);

signals:
    void activated(FilePane *pane);
    void pathChanged(const QString &newPath);
    void syncOtherRequested(const QString &path);
    void deleteRequested();
    void switchPaneRequested();
    void contextMenuRequested(FilePane *pane, const QPoint &globalPos);
    void filesDropped(const QStringList &sourcePaths, const QString &targetDir, bool moveFiles);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onItemDoubleClicked(QTreeWidgetItem *item, int column);
    void onItemChanged(QTreeWidgetItem *item, int column);
    void onDriveChanged(int index);
    void onPathEntered();
    void updateStatusLabel();

private:
    void setupUi();
    void populateDrives();
    QString formatSize(qint64 bytes) const;
    QString formatPermissions(QFileDevice::Permissions perms) const;

    QProgressBar *m_diskSpaceBar;

    bool m_isLeftPane;
    bool m_isActive;
    bool m_isPopulating;
    QString m_currentPath;
    QString m_currentTheme;

    QComboBox *m_driveCombo;
    QPushButton *m_upBtn;
    QPushButton *m_rootBtn;
    QPushButton *m_syncBtn;
    QLineEdit *m_pathEdit;
    QTreeWidget *m_fileTree;
    QLabel *m_statusLabel;
    QLabel *m_diskSpaceLabel;
};
