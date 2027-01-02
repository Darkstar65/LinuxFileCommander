#include "FilePane.h"

#include <QApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QDrag>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QStorageInfo>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <unistd.h>

namespace
{
    class DraggableFileTree : public QTreeWidget
    {
    public:
        using QTreeWidget::QTreeWidget;

    protected:
        QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override
        {
            QMimeData *mime = new QMimeData();
            QList<QUrl> urls;
            for (QTreeWidgetItem *item : items)
            {
                QString path = item->data(0, Qt::UserRole).toString();
                if (!path.isEmpty() && path != "..")
                {
                    urls.append(QUrl::fromLocalFile(path));
                }
            }
            mime->setUrls(urls);
            return mime;
        }

        QStringList mimeTypes() const override
        {
            return {"text/uri-list"};
        }
    };

    class FileNameEditDelegate : public QStyledItemDelegate
    {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;

        QWidget *createEditor(QWidget *parent,
                              const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override
        {
            if (index.column() != 0)
            {
                return nullptr;
            }
            return QStyledItemDelegate::createEditor(parent, option, index);
        }

        void setEditorData(QWidget *editor, const QModelIndex &index) const override
        {
            QStyledItemDelegate::setEditorData(editor, index);
            QLineEdit *lineEdit = qobject_cast<QLineEdit *>(editor);
            if (!lineEdit)
            {
                return;
            }

            QString text = index.data(Qt::EditRole).toString();
            bool isDir = index.data(Qt::UserRole + 1).toBool();

            QTimer::singleShot(0, lineEdit, [lineEdit, text, isDir]()
                               {
            if (!isDir)
            {
                int dotIdx = text.lastIndexOf('.');
                if (dotIdx > 0)
                {
                    lineEdit->setSelection(0, dotIdx);
                    return;
                }
            }
            lineEdit->selectAll(); });
        }
    };
} // namespace

bool FileTreeItem::operator<(const QTreeWidgetItem &other) const
{
    int col = treeWidget() ? treeWidget()->sortColumn() : 0;
    Qt::SortOrder order = treeWidget() ? treeWidget()->header()->sortIndicatorOrder() : Qt::AscendingOrder;

    bool thisIsParent = (data(0, Qt::UserRole).toString() == "..");
    bool otherIsParent = (other.data(0, Qt::UserRole).toString() == "..");

    if (thisIsParent != otherIsParent)
    {
        return (order == Qt::AscendingOrder) ? thisIsParent : !thisIsParent;
    }

    bool thisIsDir = data(0, Qt::UserRole + 1).toBool();
    bool otherIsDir = other.data(0, Qt::UserRole + 1).toBool();
    if (thisIsDir != otherIsDir)
    {
        return (order == Qt::AscendingOrder) ? thisIsDir : !thisIsDir;
    }

    if (col == 1)
    {
        return data(1, Qt::UserRole).toLongLong() < other.data(1, Qt::UserRole).toLongLong();
    }

    return text(col).compare(other.text(col), Qt::CaseInsensitive) < 0;
}

FilePane::FilePane(bool isLeftPane, QWidget *parent)
    : QWidget(parent), m_isLeftPane(isLeftPane), m_isActive(false), m_isPopulating(false), m_currentPath(QDir::homePath()), m_currentTheme("light")
{
    setupUi();
    populateDrives();
    navigateTo(m_currentPath);
}

void FilePane::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(2, 2, 2, 2);
    mainLayout->setSpacing(4);

    QHBoxLayout *topBar = new QHBoxLayout();
    topBar->setSpacing(4);

    m_driveCombo = new QComboBox(this);
    m_driveCombo->setMinimumWidth(140);

    m_upBtn = new QPushButton("..", this);
    m_upBtn->setMaximumWidth(34);
    m_upBtn->setToolTip(tr("Parent directory"));

    m_rootBtn = new QPushButton("/", this);
    m_rootBtn->setMaximumWidth(30);
    m_rootBtn->setToolTip(tr("Root directory"));

    m_syncBtn = new QPushButton(m_isLeftPane ? "=>" : "<=", this);
    m_syncBtn->setMaximumWidth(36);
    m_syncBtn->setToolTip(tr("Sync current path to other pane"));

    m_pathEdit = new QLineEdit(this);

    topBar->addWidget(m_driveCombo);
    topBar->addWidget(m_upBtn);
    topBar->addWidget(m_rootBtn);
    topBar->addWidget(m_syncBtn);
    topBar->addWidget(m_pathEdit, 1);

    mainLayout->addLayout(topBar);

    m_fileTree = new DraggableFileTree(this);
    m_fileTree->setColumnCount(4);
    m_fileTree->setHeaderLabels({tr("Name"), tr("Size"), tr("Modified"), tr("Permissions")});
    m_fileTree->setRootIsDecorated(false);
    m_fileTree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_fileTree->setAllColumnsShowFocus(true);
    m_fileTree->setSortingEnabled(true);
    m_fileTree->sortByColumn(0, Qt::AscendingOrder);
    m_fileTree->setAcceptDrops(true);
    m_fileTree->setDragEnabled(true);
    m_fileTree->setDragDropMode(QAbstractItemView::DragDrop);
    m_fileTree->setDefaultDropAction(Qt::IgnoreAction);
    m_fileTree->setEditTriggers(QAbstractItemView::SelectedClicked | QAbstractItemView::EditKeyPressed);
    m_fileTree->setItemDelegateForColumn(0, new FileNameEditDelegate(m_fileTree));

    m_fileTree->header()->setStretchLastSection(false);
    m_fileTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_fileTree->header()->setSectionResizeMode(1, QHeaderView::Interactive);
    m_fileTree->header()->setSectionResizeMode(2, QHeaderView::Interactive);
    m_fileTree->header()->setSectionResizeMode(3, QHeaderView::Fixed);

    m_fileTree->setColumnWidth(1, 95);
    m_fileTree->setColumnWidth(2, 135);
    m_fileTree->setColumnWidth(3, 95);

    m_fileTree->installEventFilter(this);
    m_fileTree->viewport()->installEventFilter(this);
    m_pathEdit->installEventFilter(this);

    mainLayout->addWidget(m_fileTree, 1);

    QHBoxLayout *bottomLayout = new QHBoxLayout();
    bottomLayout->setSpacing(6);

    m_statusLabel = new QLabel(tr("Ready"), this);
    m_statusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_diskSpaceLabel = new QLabel(this);
    m_diskSpaceLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    bottomLayout->addWidget(m_statusLabel, 1);
    bottomLayout->addWidget(m_diskSpaceLabel);

    m_diskSpaceBar = new QProgressBar(this);
    m_diskSpaceBar->setRange(0, 100);
    m_diskSpaceBar->setValue(0);
    m_diskSpaceBar->setFixedWidth(110);
    m_diskSpaceBar->setFixedHeight(18);
    m_diskSpaceBar->setTextVisible(false);
    m_diskSpaceBar->setObjectName("paneDiskSpaceBar");

    bottomLayout->addWidget(m_diskSpaceBar);

    mainLayout->addLayout(bottomLayout);

    connect(m_fileTree, &QTreeWidget::itemDoubleClicked, this, &FilePane::onItemDoubleClicked);
    connect(m_fileTree, &QTreeWidget::itemChanged, this, &FilePane::onItemChanged);
    connect(m_fileTree, &QTreeWidget::itemSelectionChanged, this, &FilePane::updateStatusLabel);
    connect(m_driveCombo, QOverload<int>::of(&QComboBox::activated), this, &FilePane::onDriveChanged);
    connect(m_pathEdit, &QLineEdit::returnPressed, this, &FilePane::onPathEntered);

    connect(m_upBtn, &QPushButton::clicked, this, &FilePane::navigateUp);
    connect(m_rootBtn, &QPushButton::clicked, this, [this]()
            { navigateTo("/"); });
    connect(m_syncBtn, &QPushButton::clicked, this, [this]()
            { emit syncOtherRequested(m_currentPath); });

    QFileSystemWatcher *mediaWatcher = new QFileSystemWatcher(this);
    QString mediaUserDir = QString("/media/%1").arg(qEnvironmentVariable("USER"));
    if (QDir(mediaUserDir).exists())
    {
        mediaWatcher->addPath(mediaUserDir);
    }
    connect(mediaWatcher, &QFileSystemWatcher::directoryChanged, this, [this]()
            { populateDrives(); });
}

void FilePane::populateDrives()
{
    QSignalBlocker blocker(m_driveCombo);
    m_driveCombo->clear();

    m_driveCombo->addItem(tr("Home (~)"), QDir::homePath());
    m_driveCombo->addItem(tr("Filesystem (/)"), "/");

    const auto volumes = QStorageInfo::mountedVolumes();
    for (const QStorageInfo &storage : volumes)
    {
        if (!storage.isValid() || !storage.isReady())
        {
            continue;
        }
        QString rootPath = storage.rootPath();
        if (rootPath == "/" || rootPath.startsWith("/boot") || rootPath.startsWith("/snap") || rootPath.startsWith("/run/user"))
        {
            continue;
        }
        QString label = storage.displayName();
        if (label.isEmpty())
        {
            label = rootPath;
        }
        m_driveCombo->addItem(QString("%1 (%2)").arg(label, rootPath), rootPath);
    }

    QString gvfsDir = QString("/run/user/%1/gvfs").arg(getuid());
    QDir gvfs(gvfsDir);
    if (gvfs.exists())
    {
        const QFileInfoList mounts = gvfs.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo &m : mounts)
        {
            m_driveCombo->addItem(tr("Network: %1").arg(m.fileName()), m.absoluteFilePath());
        }
    }
}

QString FilePane::currentPath() const
{
    return m_currentPath;
}

void FilePane::navigateTo(const QString &path)
{
    QString targetPath = path.trimmed();
    if (targetPath.isEmpty())
    {
        return;
    }

    QFileInfo info(targetPath);
    if (!info.exists() || !info.isDir())
    {
        return;
    }

    QString resolved = QDir(targetPath).canonicalPath();
    m_currentPath = resolved.isEmpty() ? QDir(targetPath).absolutePath() : resolved;

    populateDrives();

    {
        QSignalBlocker blocker(m_driveCombo);
        int bestIdx = -1;
        int bestLen = -1;
        for (int i = 0; i < m_driveCombo->count(); ++i)
        {
            QString drivePath = m_driveCombo->itemData(i).toString();
            if (!drivePath.isEmpty() && m_currentPath.startsWith(drivePath) && drivePath.length() > bestLen)
            {
                bestLen = drivePath.length();
                bestIdx = i;
            }
        }
        if (bestIdx >= 0)
        {
            m_driveCombo->setCurrentIndex(bestIdx);
        }
    }

    refresh();
    emit pathChanged(m_currentPath);
}

void FilePane::navigateUp()
{
    QDir dir(m_currentPath);
    if (dir.cdUp())
    {
        QString previousDirName = QFileInfo(m_currentPath).fileName();
        navigateTo(dir.absolutePath());
        selectAndScrollTo(previousDirName);
    }
}

void FilePane::refresh()
{
    m_isPopulating = true;
    m_fileTree->setSortingEnabled(false);
    m_fileTree->clear();

    QDir dir(m_currentPath);
    if (!dir.exists())
    {
        m_currentPath = QDir::homePath();
        dir.setPath(m_currentPath);
    }

    m_pathEdit->setText(m_currentPath);

    if (!dir.isRoot())
    {
        FileTreeItem *upItem = new FileTreeItem(m_fileTree);
        upItem->setText(0, "[..]");
        upItem->setText(1, "");
        upItem->setIcon(0, style()->standardIcon(QStyle::SP_FileDialogToParent));
        upItem->setData(0, Qt::UserRole, "..");
        upItem->setData(0, Qt::UserRole + 1, true);
        upItem->setData(1, Qt::UserRole, -1LL);
        upItem->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
        upItem->setFlags(upItem->flags() & ~Qt::ItemIsEditable);
    }
    const QFileInfoList entries = dir.entryInfoList(
        QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
        QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
    QStyle *st = style();
    for (const QFileInfo &info : entries)
    {
        FileTreeItem *item = new FileTreeItem(m_fileTree);
        bool isDir = info.isDir();
        item->setText(0, info.fileName());
        item->setText(1, isDir ? "" : formatSize(info.size()));
        item->setText(2, info.lastModified().toString("dd.MM.yyyy HH:mm"));
        item->setText(3, formatPermissions(info.permissions()));
        item->setIcon(0, isDir
                             ? st->standardIcon(QStyle::SP_DirIcon)
                             : st->standardIcon(QStyle::SP_FileIcon));
        item->setData(0, Qt::UserRole, info.absoluteFilePath());
        item->setData(0, Qt::UserRole + 1, isDir);
        item->setData(1, Qt::UserRole, isDir ? -1LL : info.size());
        item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
        item->setFlags(item->flags() | Qt::ItemIsEditable);
    }
    m_fileTree->setSortingEnabled(true);
    m_isPopulating = false;
    updateStatusLabel();
}
void FilePane::startInlineRename()
{
    QTreeWidgetItem *item = m_fileTree->currentItem();
    if (!item)
    {
        return;
    }
    QString path = item->data(0, Qt::UserRole).toString();
    if (path.isEmpty() || path == "..")
    {
        return;
    }
    m_fileTree->editItem(item, 0);
}
void FilePane::onItemChanged(QTreeWidgetItem *item, int column)
{
    if (m_isPopulating || !item || column != 0)
    {
        return;
    }
    QString oldPath = item->data(0, Qt::UserRole).toString();
    if (oldPath.isEmpty() || oldPath == "..")
    {
        return;
    }
    QString newName = item->text(0).trimmed();
    QFileInfo oldInfo(oldPath);
    if (newName.isEmpty() || newName == "." || newName == ".." || newName.contains('/'))
    {
        m_isPopulating = true;
        item->setText(0, oldInfo.fileName());
        m_isPopulating = false;
        return;
    }
    if (newName == oldInfo.fileName())
    {
        return;
    }
    QString newPath = oldInfo.dir().filePath(newName);
    if (QFileInfo::exists(newPath))
    {
        QMessageBox::warning(this,
                             tr("Rename Error"),
                             tr("An item named '%1' already exists.").arg(newName));
        m_isPopulating = true;
        item->setText(0, oldInfo.fileName());
        m_isPopulating = false;
        return;
    }
    if (QFile::rename(oldPath, newPath))
    {
        m_isPopulating = true;
        item->setData(0, Qt::UserRole, newPath);
        m_isPopulating = false;
        selectAndScrollTo(newName);
    }
    else
    {
        QMessageBox::warning(this,
                             tr("Rename Error"),
                             tr("Could not rename '%1' to '%2'.").arg(oldInfo.fileName(), newName));
        m_isPopulating = true;
        item->setText(0, oldInfo.fileName());
        m_isPopulating = false;
    }
}
QStringList FilePane::selectedPaths() const
{
    QStringList list;
    const auto items = m_fileTree->selectedItems();
    for (QTreeWidgetItem *item : items)
    {
        QString p = item->data(0, Qt::UserRole).toString();
        if (!p.isEmpty() && p != "..")
        {
            list.append(p);
        }
    }
    if (list.isEmpty())
    {
        QString cur = currentItemPath();
        if (!cur.isEmpty())
        {
            list.append(cur);
        }
    }
    return list;
}
QString FilePane::currentItemPath() const
{
    QTreeWidgetItem *item = m_fileTree->currentItem();
    if (!item)
    {
        return QString();
    }
    QString p = item->data(0, Qt::UserRole).toString();
    if (p == "..")
    {
        return QString();
    }
    return p;
}
void FilePane::selectAll()
{
    for (int i = 0; i < m_fileTree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *item = m_fileTree->topLevelItem(i);
        if (item->data(0, Qt::UserRole).toString() != "..")
        {
            item->setSelected(true);
        }
    }
}
void FilePane::invertSelection()
{
    for (int i = 0; i < m_fileTree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *item = m_fileTree->topLevelItem(i);
        if (item->data(0, Qt::UserRole).toString() != "..")
        {
            item->setSelected(!item->isSelected());
        }
    }
}
void FilePane::clearAllSelections()
{
    m_fileTree->clearSelection();
}
void FilePane::selectFileByName(const QString &fileName)
{
    for (int i = 0; i < m_fileTree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *item = m_fileTree->topLevelItem(i);
        if (item->text(0) == fileName)
        {
            item->setSelected(true);
            break;
        }
    }
}
void FilePane::selectAndScrollTo(const QString &fileName)
{
    for (int i = 0; i < m_fileTree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *item = m_fileTree->topLevelItem(i);
        if (item->text(0) == fileName)
        {
            m_fileTree->setCurrentItem(item);
            m_fileTree->scrollToItem(item, QAbstractItemView::PositionAtCenter);
            break;
        }
    }
}
void FilePane::setActive(bool active)
{
    m_isActive = active;
    if (!m_isActive && m_fileTree)
    {
        m_fileTree->clearSelection();
    }
    applyTheme(m_currentTheme);
}
void FilePane::setControlsEnabled(bool enabled)
{
    m_driveCombo->setEnabled(enabled);
    m_upBtn->setEnabled(enabled);
    m_rootBtn->setEnabled(enabled);
    m_syncBtn->setEnabled(enabled);
    m_pathEdit->setEnabled(enabled);
    m_fileTree->setEnabled(enabled);
}
void FilePane::focusFileList()
{
    m_fileTree->setFocus();
}
void FilePane::applyTheme(const QString &themeName)
{
    m_currentTheme = themeName;
    if (themeName == "dark")
    {
        QString border = m_isActive ? "#2b7de9" : "#3f3f46";
        QString bg = m_isActive ? "#1e242b" : "#1e1e1e";
        QString sel = m_isActive ? "#2b7de9" : "transparent";
        m_fileTree->setStyleSheet(QString(
                                      "QTreeWidget { background-color: %1; color: #e0e0e0; border: 2px solid %2; }"
                                      "QTreeWidget::item:selected { background-color: %3; color: #ffffff; }"
                                      "QHeaderView::section { background-color: #2d2d30; color: #e0e0e0; border: 1px solid #3f3f46; padding: 3px; }")
                                      .arg(bg, border, sel));
        m_pathEdit->setStyleSheet(QString("background-color: %1; color: #ffffff; font-weight: bold;")
                                      .arg(m_isActive ? "#1f4e8c" : "#2d2d30"));
    }
    else if (themeName == "classic")
    {
        QString border = m_isActive ? "#000080" : "#808080";
        QString bg = m_isActive ? "#eef6ff" : "#ffffff";
        QString sel = m_isActive ? "#000080" : "transparent";
        QString selText = m_isActive ? "#ffffff" : "#000000";
        m_fileTree->setStyleSheet(QString(
                                      "QTreeWidget { background-color: %1; color: #000000; border: 2px solid %2; }"
                                      "QTreeWidget::item:selected { background-color: %3; color: %4; }")
                                      .arg(bg, border, sel, selText));
        m_pathEdit->setStyleSheet(QString("background-color: %1; color: %2; font-weight: bold;")
                                      .arg(m_isActive ? "#000080" : "#d4d0c8")
                                      .arg(m_isActive ? "#ffffff" : "#000000"));
    }
    else
    {
        QString border = m_isActive ? "#2b7de9" : "#c0c0c0";
        QString bg = m_isActive ? "#eef6ff" : "#ffffff";
        QString sel = m_isActive ? "#2b7de9" : "transparent";
        QString selText = m_isActive ? "#ffffff" : "#000000";
        m_fileTree->setStyleSheet(QString(
                                      "QTreeWidget { background-color: %1; color: #000000; border: 2px solid %2; }"
                                      "QTreeWidget::item:selected { background-color: %3; color: %4; }")
                                      .arg(bg, border, sel, selText));
        m_pathEdit->setStyleSheet(m_isActive
                                      ? "background-color: #2b7de9; color: #ffffff; font-weight: bold;"
                                      : "");
    }
}
bool FilePane::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress)
    {
        emit activated(this);
        if (watched == m_fileTree->viewport())
        {
            QMouseEvent *me = static_cast<QMouseEvent *>(event);
            if (me->button() == Qt::RightButton)
            {
                QTreeWidgetItem *item = m_fileTree->itemAt(me->pos());
                if (item && !item->isSelected())
                {
                    m_fileTree->clearSelection();
                    m_fileTree->setCurrentItem(item);
                    item->setSelected(true);
                }
                emit contextMenuRequested(this, me->globalPosition().toPoint());
                return true;
            }
        }
    }
    else if (watched == m_fileTree && event->type() == QEvent::KeyPress)
    {
        // Während der Inline-Umbenennung Tasten direkt an den Texteditor durchlassen
        if (qobject_cast<QLineEdit *>(QApplication::focusWidget()) != nullptr)
        {
            return QWidget::eventFilter(watched, event);
        }

        QKeyEvent *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_F2)
        {
            startInlineRename();
            return true;
        }
        if (ke->key() == Qt::Key_Tab)
        {
            emit switchPaneRequested();
            return true;
        }
        if (ke->key() == Qt::Key_Backspace)
        {
            navigateUp();
            return true;
        }
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter)
        {
            QTreeWidgetItem *cur = m_fileTree->currentItem();
            if (cur)
            {
                onItemDoubleClicked(cur, 0);
            }
            return true;
        }
        if (ke->key() == Qt::Key_Delete)
        {
            emit deleteRequested();
            return true;
        }
    }
    else if (watched == m_fileTree->viewport() && event->type() == QEvent::Drop)
    {
        QDropEvent *de = static_cast<QDropEvent *>(event);
        if (de->mimeData()->hasUrls())
        {
            QStringList paths;
            for (const QUrl &url : de->mimeData()->urls())
            {
                if (url.isLocalFile())
                {
                    paths.append(url.toLocalFile());
                }
            }
            if (!paths.isEmpty())
            {
                bool moveFiles = (de->modifiers() & Qt::ShiftModifier);
                de->setDropAction(Qt::IgnoreAction);
                de->accept();
                emit filesDropped(paths, m_currentPath, moveFiles);
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}
void FilePane::onItemDoubleClicked(QTreeWidgetItem *item, int column)
{
    Q_UNUSED(column);
    if (!item)
    {
        return;
    }
    QString path = item->data(0, Qt::UserRole).toString();
    if (path == "..")
    {
        navigateUp();
        return;
    }
    QFileInfo info(path);
    if (info.isDir())
    {
        navigateTo(path);
    }
    else
    {
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    }
}
void FilePane::onDriveChanged(int index)
{
    QString path = m_driveCombo->itemData(index).toString();
    if (!path.isEmpty())
    {
        navigateTo(path);
    }
}
void FilePane::onPathEntered()
{
    QString path = m_pathEdit->text().trimmed();
    if (QDir(path).exists())
    {
        navigateTo(path);
    }
    else
    {
        m_pathEdit->setText(m_currentPath);
    }
}
void FilePane::updateStatusLabel()
{
    int totalCount = 0;
    int selectedCount = 0;
    qint64 selectedBytes = 0;
    for (int i = 0; i < m_fileTree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *item = m_fileTree->topLevelItem(i);
        QString p = item->data(0, Qt::UserRole).toString();
        if (p == "..")
        {
            continue;
        }
        totalCount++;
        if (item->isSelected())
        {
            selectedCount++;
            qint64 sz = item->data(1, Qt::UserRole).toLongLong();
            if (sz > 0)
            {
                selectedBytes += sz;
            }
        }
    }
    m_statusLabel->setText(tr("%1 of %2 items selected (%3)")
                               .arg(selectedCount)
                               .arg(totalCount)
                               .arg(formatSize(selectedBytes)));
    QStorageInfo storage(m_currentPath);
    if (storage.isValid() && storage.isReady() && storage.bytesTotal() > 0)
    {
        qint64 freeBytes = storage.bytesAvailable();
        qint64 totalBytes = storage.bytesTotal();
        int usedPercent = static_cast<int>(((totalBytes - freeBytes) * 100) / totalBytes);
        m_diskSpaceLabel->setText(tr("Free: %1 of %2 (%3% used)")
                                      .arg(formatSize(freeBytes))
                                      .arg(formatSize(totalBytes))
                                      .arg(usedPercent));

        m_diskSpaceBar->setVisible(true);
        m_diskSpaceBar->setValue(usedPercent);
        m_diskSpaceBar->setFormat(tr("%1% (%2 free)").arg(usedPercent).arg(formatSize(freeBytes)));

        // Ab 85 % Warnfarbe (Orange/Rot), sonst klassisches Blau; ab 48 % weiße Schrift
        QString chunkColor;
        if (usedPercent >= 90)
        {
            chunkColor = "#d93025"; // Rot ab 90 %
        }
        else if (usedPercent >= 75)
        {
            chunkColor = "#e37400"; // Orange ab 75 %
        }
        else
        {
            chunkColor = "#28a745"; // Grün über 50 %
        }
        // else
        // {
        //     chunkColor = "#2b7de9"; // Blau bis 50 %
        // }

        QString textColor = (usedPercent >= 48) ? "#ffffff" : "#000000";

        m_diskSpaceBar->setStyleSheet(QString(
                                          "QProgressBar#paneDiskSpaceBar {"
                                          "  border: 1px solid #888888;"
                                          "  border-radius: 3px;"
                                          "  text-align: center;"
                                          "  font-size: 8.5pt;"
                                          "  font-weight: bold;"
                                          "  color: %1;"
                                          "  background-color: #e6e6e6;"
                                          "}"
                                          "QProgressBar#paneDiskSpaceBar::chunk {"
                                          "  background-color: %2;"
                                          "  border-radius: 2px;"
                                          "}")
                                          .arg(textColor, chunkColor));
    }
    else
    {
        m_diskSpaceLabel->clear();
        m_diskSpaceBar->setVisible(false);
    }
}
QString FilePane::formatSize(qint64 bytes) const
{
    if (bytes < 1024)
    {
        return QString("%1 B").arg(bytes);
    }
    double kb = bytes / 1024.0;
    if (kb < 1024.0)
    {
        return QString("%1 KB").arg(kb, 0, 'f', 1);
    }
    double mb = kb / 1024.0;
    if (mb < 1024.0)
    {
        return QString("%1 MB").arg(mb, 0, 'f', 2);
    }
    double gb = mb / 1024.0;
    return QString("%1 GB").arg(gb, 0, 'f', 2);
}
QString FilePane::formatPermissions(QFileDevice::Permissions perms) const
{
    QString s;
    s += (perms & QFileDevice::ReadOwner) ? 'r' : '-';
    s += (perms & QFileDevice::WriteOwner) ? 'w' : '-';
    s += (perms & QFileDevice::ExeOwner) ? 'x' : '-';
    s += (perms & QFileDevice::ReadGroup) ? 'r' : '-';
    s += (perms & QFileDevice::WriteGroup) ? 'w' : '-';
    s += (perms & QFileDevice::ExeGroup) ? 'x' : '-';
    s += (perms & QFileDevice::ReadOther) ? 'r' : '-';
    s += (perms & QFileDevice::WriteOther) ? 'w' : '-';
    s += (perms & QFileDevice::ExeOther) ? 'x' : '-';
    return s;
}
