#include "DuplicateFinderDialog.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMap>
#include <QMessageBox>
#include <QMetaObject>
#include <QVBoxLayout>
#include <thread>
#include <QPalette>

DuplicateFinderDialog::DuplicateFinderDialog(const QString &startDir, QWidget *parent)
    : QDialog(parent), m_startDir(startDir), m_scanning(false), m_cancelRequested(false)
{
    setWindowTitle(tr("Duplicate Finder"));
    resize(880, 560);

    setupUi();
}

DuplicateFinderDialog::~DuplicateFinderDialog()
{
    m_cancelRequested.store(true);
}

void DuplicateFinderDialog::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(8);

    QHBoxLayout *topLayout = new QHBoxLayout();
    topLayout->addWidget(new QLabel(tr("Directory:"), this));
    m_dirEdit = new QLineEdit(m_startDir, this);
    topLayout->addWidget(m_dirEdit, 1);
    mainLayout->addLayout(topLayout);

    QHBoxLayout *optLayout = new QHBoxLayout();
    m_subDirsCheck = new QCheckBox(tr("Include subdirectories"), this);
    m_subDirsCheck->setChecked(true);
    m_ignoreEmptyCheck = new QCheckBox(tr("Ignore empty files (0 bytes)"), this);
    m_ignoreEmptyCheck->setChecked(true);

    m_scanBtn = new QPushButton(tr("Scan for Duplicates"), this);
    m_scanBtn->setDefault(true);
    m_stopBtn = new QPushButton(tr("Stop"), this);
    m_stopBtn->setEnabled(false);

    optLayout->addWidget(m_subDirsCheck);
    optLayout->addWidget(m_ignoreEmptyCheck);
    optLayout->addStretch(1);
    optLayout->addWidget(m_scanBtn);
    optLayout->addWidget(m_stopBtn);
    mainLayout->addLayout(optLayout);

    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(4);
    m_tree->setHeaderLabels({tr("File Name"), tr("Path"), tr("Size"), tr("SHA-256 Hash")});
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Interactive);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(3, QHeaderView::Interactive);
    mainLayout->addWidget(m_tree, 1);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    mainLayout->addWidget(m_progressBar);

    m_progressBar->setObjectName("duplicateProgressBar");

    auto updateProgressStyle = [this](int val)
    {
        bool overText = (val >= 50);
        QString textColor = overText ? "#ffffff" : "#000000";

        m_progressBar->setStyleSheet(QString(
                                         "QProgressBar#duplicateProgressBar {"
                                         "  border: 1px solid #888888;"
                                         "  border-radius: 3px;"
                                         "  text-align: center;"
                                         "  font-weight: bold;"
                                         "  color: %1;"
                                         "  background-color: #e6e6e6;"
                                         "}"
                                         "QProgressBar#duplicateProgressBar::chunk {"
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

    QHBoxLayout *bottomLayout = new QHBoxLayout();
    m_statusLabel = new QLabel(tr("Ready"), this);
    m_selectDupBtn = new QPushButton(tr("Select All Duplicates (Keep First)"), this);
    m_selectDupBtn->setEnabled(false);
    m_deleteBtn = new QPushButton(tr("Delete Selected"), this);
    m_deleteBtn->setEnabled(false);
    m_closeBtn = new QPushButton(tr("Close"), this);

    bottomLayout->addWidget(m_statusLabel, 1);
    bottomLayout->addWidget(m_selectDupBtn);
    bottomLayout->addWidget(m_deleteBtn);
    bottomLayout->addWidget(m_closeBtn);
    mainLayout->addLayout(bottomLayout);

    connect(m_scanBtn, &QPushButton::clicked, this, &DuplicateFinderDialog::onStartScan);
    connect(m_stopBtn, &QPushButton::clicked, this, &DuplicateFinderDialog::onStopScan);
    connect(m_selectDupBtn, &QPushButton::clicked, this, &DuplicateFinderDialog::onSelectDuplicates);
    connect(m_deleteBtn, &QPushButton::clicked, this, &DuplicateFinderDialog::onDeleteSelected);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::accept);
}

QString DuplicateFinderDialog::computeFileHash(const QString &filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
    {
        return QString();
    }

    QCryptographicHash hash(QCryptographicHash::Sha256);
    while (!file.atEnd())
    {
        if (m_cancelRequested.load())
        {
            return QString();
        }
        hash.addData(file.read(65536));
    }

    return QString::fromLatin1(hash.result().toHex());
}

void DuplicateFinderDialog::onStartScan()
{
    if (m_scanning.load())
    {
        return;
    }

    QString dirPath = m_dirEdit->text().trimmed();
    if (!QDir(dirPath).exists())
    {
        QMessageBox::warning(this, tr("Notice"), tr("Directory not found."));
        return;
    }

    bool includeSubDirs = m_subDirsCheck->isChecked();
    bool ignoreEmpty = m_ignoreEmptyCheck->isChecked();

    m_tree->clear();
    m_selectDupBtn->setEnabled(false);
    m_deleteBtn->setEnabled(false);
    m_scanning.store(true);
    m_cancelRequested.store(false);
    m_scanBtn->setEnabled(false);
    m_stopBtn->setEnabled(true);
    m_progressBar->setValue(0);
    m_statusLabel->setText(tr("Collecting files..."));

    std::thread([this, dirPath, includeSubDirs, ignoreEmpty]()
                {
        QMap<qint64, QStringList> sizeGroups;
        QDirIterator::IteratorFlags flags = includeSubDirs
            ? QDirIterator::Subdirectories
            : QDirIterator::NoIteratorFlags;

        QDirIterator it(dirPath, QDir::Files | QDir::Hidden | QDir::System, flags);
        while (it.hasNext())
        {
            if (m_cancelRequested.load())
            {
                break;
            }

            QString path = it.next();
            QFileInfo info(path);
            if (info.isSymLink())
            {
                continue;
            }
            qint64 sz = info.size();
            if (ignoreEmpty && sz == 0)
            {
                continue;
            }
            sizeGroups[sz].append(path);
        }

        QStringList candidates;
        for (auto mapIt = sizeGroups.constBegin(); mapIt != sizeGroups.constEnd(); ++mapIt)
        {
            if (mapIt.value().size() > 1)
            {
                candidates.append(mapIt.value());
            }
        }

        QMap<QString, QStringList> hashGroups;
        int total = candidates.size();
        for (int i = 0; i < total; ++i)
        {
            if (m_cancelRequested.load())
            {
                break;
            }

            const QString& path = candidates.at(i);
            int percent = total > 0 ? ((i + 1) * 100) / total : 100;
            QMetaObject::invokeMethod(this, [this, percent, i, total]()
            {
                m_progressBar->setValue(percent);
                m_statusLabel->setText(tr("Hashing file %1 of %2...").arg(i + 1).arg(total));
            }, Qt::QueuedConnection);

            QString h = computeFileHash(path);
            if (!h.isEmpty())
            {
                hashGroups[h].append(path);
            }
        }

        QMetaObject::invokeMethod(this, [this, hashGroups]()
        {
            int groupCount = 0;
            for (auto hIt = hashGroups.constBegin(); hIt != hashGroups.constEnd(); ++hIt)
            {
                if (hIt.value().size() < 2)
                {
                    continue;
                }

                groupCount++;
                QFileInfo firstInfo(hIt.value().first());
                QTreeWidgetItem* groupItem = new QTreeWidgetItem(m_tree);
                groupItem->setText(0, tr("Group %1 (%2 files)").arg(groupCount).arg(hIt.value().size()));
                groupItem->setText(2, QString("%1 B").arg(firstInfo.size()));
                groupItem->setText(3, hIt.key().left(16) + "...");
                groupItem->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
                groupItem->setExpanded(true);

                for (int idx = 0; idx < hIt.value().size(); ++idx)
                {
                    QFileInfo fInfo(hIt.value().at(idx));
                    QTreeWidgetItem* child = new QTreeWidgetItem(groupItem);
                    child->setText(0, fInfo.fileName());
                    child->setText(1, fInfo.absolutePath());
                    child->setText(2, QString("%1 B").arg(fInfo.size()));
                    child->setText(3, hIt.key());
                    child->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
                    child->setData(0, Qt::UserRole, fInfo.absoluteFilePath());
                    child->setFlags(child->flags() | Qt::ItemIsUserCheckable);
                    child->setCheckState(0, idx == 0 ? Qt::Unchecked : Qt::Checked);
                }
            }

            m_scanning.store(false);
            m_scanBtn->setEnabled(true);
            m_stopBtn->setEnabled(false);
            m_progressBar->setRange(0, 100);
            m_progressBar->setValue(0);

            if (groupCount == 0)
            {
                m_statusLabel->setText(tr("No duplicate files found."));
                QMessageBox::information(this, tr("Duplicate Finder"), tr("No duplicate files found."));
            }
            else
            {
                m_statusLabel->setText(tr("%1 duplicate group(s) found.").arg(groupCount));
                m_selectDupBtn->setEnabled(true);
                m_deleteBtn->setEnabled(true);
            }
        }, Qt::QueuedConnection); })
        .detach();
}

void DuplicateFinderDialog::onStopScan()
{
    m_cancelRequested.store(true);
}

void DuplicateFinderDialog::onSelectDuplicates()
{
    for (int g = 0; g < m_tree->topLevelItemCount(); ++g)
    {
        QTreeWidgetItem *groupItem = m_tree->topLevelItem(g);
        for (int c = 0; c < groupItem->childCount(); ++c)
        {
            QTreeWidgetItem *child = groupItem->child(c);
            child->setCheckState(0, c == 0 ? Qt::Unchecked : Qt::Checked);
        }
    }
}

void DuplicateFinderDialog::onDeleteSelected()
{
    QList<QTreeWidgetItem *> toDelete;
    for (int g = 0; g < m_tree->topLevelItemCount(); ++g)
    {
        QTreeWidgetItem *groupItem = m_tree->topLevelItem(g);
        for (int c = 0; c < groupItem->childCount(); ++c)
        {
            QTreeWidgetItem *child = groupItem->child(c);
            if (child->checkState(0) == Qt::Checked)
            {
                toDelete.append(child);
            }
        }
    }

    if (toDelete.isEmpty())
    {
        QMessageBox::information(this, tr("Notice"), tr("Please select the duplicate files you want to delete."));
        return;
    }
    QMessageBox msgBox(this);
    msgBox.setIcon(QMessageBox::Warning);
    msgBox.setWindowTitle(tr("Confirm Deletion"));
    msgBox.setText(tr("Permanently delete %1 selected duplicate file(s)?").arg(toDelete.size()));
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
    int deletedCount = 0;
    for (QTreeWidgetItem *item : toDelete)
    {
        QString path = item->data(0, Qt::UserRole).toString();
        if (QFile::remove(path))
        {
            deletedCount++;
            delete item;
        }
    }
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_statusLabel->setText(tr("%1 duplicate file(s) deleted.").arg(deletedCount));
}
