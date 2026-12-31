#include "SearchDialog.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMetaObject>
#include <QTextStream>
#include <QVBoxLayout>
#include <thread>

SearchDialog::SearchDialog(const QString &startDir, const QString &initialPattern, QWidget *parent)
    : QDialog(parent), m_cancelSearch(false), m_isSearching(false)
{
    setWindowTitle(tr("Search Files"));
    resize(820, 520);

    setupUi(startDir, initialPattern);
}

SearchDialog::~SearchDialog()
{
    m_cancelSearch.store(true);
}

QString SearchDialog::selectedFilePath() const
{
    return m_selectedFilePath;
}

void SearchDialog::setupUi(const QString &startDir, const QString &initialPattern)
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(8);

    QFormLayout *formLayout = new QFormLayout();
    formLayout->setSpacing(6);

    m_dirEdit = new QLineEdit(startDir, this);
    m_patternEdit = new QLineEdit(initialPattern.isEmpty() ? "*" : initialPattern, this);
    m_patternEdit->setPlaceholderText(tr("e.g. *.pdf or *report*"));

    m_contentEdit = new QLineEdit(this);
    m_contentEdit->setPlaceholderText(tr("Search inside text files..."));

    formLayout->addRow(tr("Directory:"), m_dirEdit);
    formLayout->addRow(tr("File mask:"), m_patternEdit);
    formLayout->addRow(tr("Containing text (optional):"), m_contentEdit);

    mainLayout->addLayout(formLayout);

    QHBoxLayout *optionsLayout = new QHBoxLayout();
    m_subDirsCheck = new QCheckBox(tr("Include subdirectories"), this);
    m_subDirsCheck->setChecked(true);
    m_caseSensitiveCheck = new QCheckBox(tr("Case sensitive"), this);
    m_caseSensitiveCheck->setChecked(false);

    optionsLayout->addWidget(m_subDirsCheck);
    optionsLayout->addWidget(m_caseSensitiveCheck);
    optionsLayout->addStretch(1);

    mainLayout->addLayout(optionsLayout);

    m_resultTree = new QTreeWidget(this);
    m_resultTree->setColumnCount(4);
    m_resultTree->setHeaderLabels({tr("Name"), tr("Path"), tr("Size"), tr("Modified")});
    m_resultTree->setRootIsDecorated(false);
    m_resultTree->setSortingEnabled(true);
    m_resultTree->header()->setSectionResizeMode(0, QHeaderView::Interactive);
    m_resultTree->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_resultTree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_resultTree->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);

    mainLayout->addWidget(m_resultTree, 1);

    QHBoxLayout *bottomLayout = new QHBoxLayout();
    m_statusLabel = new QLabel(tr("Ready"), this);
    m_searchBtn = new QPushButton(tr("Start Search"), this);
    m_searchBtn->setDefault(true);
    m_stopBtn = new QPushButton(tr("Stop"), this);
    m_stopBtn->setEnabled(false);
    m_openBtn = new QPushButton(tr("Jump to File"), this);
    m_openBtn->setEnabled(false);
    m_closeBtn = new QPushButton(tr("Close"), this);

    bottomLayout->addWidget(m_statusLabel, 1);
    bottomLayout->addWidget(m_searchBtn);
    bottomLayout->addWidget(m_stopBtn);
    bottomLayout->addWidget(m_openBtn);
    bottomLayout->addWidget(m_closeBtn);

    mainLayout->addLayout(bottomLayout);

    connect(m_searchBtn, &QPushButton::clicked, this, &SearchDialog::onSearchClicked);
    connect(m_patternEdit, &QLineEdit::returnPressed, this, &SearchDialog::onSearchClicked);
    connect(m_contentEdit, &QLineEdit::returnPressed, this, &SearchDialog::onSearchClicked);
    connect(m_stopBtn, &QPushButton::clicked, this, &SearchDialog::onStopClicked);
    connect(m_openBtn, &QPushButton::clicked, this, [this]()
            {
        QTreeWidgetItem* item = m_resultTree->currentItem();
        if (item)
        {
            onItemActivated(item, 0);
        } });
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_resultTree, &QTreeWidget::itemSelectionChanged, this, [this]()
            { m_openBtn->setEnabled(!m_resultTree->selectedItems().isEmpty()); });
    connect(m_resultTree, &QTreeWidget::itemDoubleClicked, this, &SearchDialog::onItemActivated);
}

void SearchDialog::onSearchClicked()
{
    if (m_isSearching.load())
    {
        return;
    }

    QString dirPath = m_dirEdit->text().trimmed();
    if (!QDir(dirPath).exists())
    {
        m_statusLabel->setText(tr("Directory not found."));
        return;
    }

    QString pattern = m_patternEdit->text().trimmed();
    if (pattern.isEmpty())
    {
        pattern = "*";
    }

    QString contentQuery = m_contentEdit->text();
    bool includeSubDirs = m_subDirsCheck->isChecked();
    bool caseSensitive = m_caseSensitiveCheck->isChecked();

    m_resultTree->clear();
    m_openBtn->setEnabled(false);
    m_isSearching.store(true);
    m_cancelSearch.store(false);
    m_searchBtn->setEnabled(false);
    m_stopBtn->setEnabled(true);
    m_statusLabel->setText(tr("Searching..."));

    std::thread([this, dirPath, pattern, contentQuery, includeSubDirs, caseSensitive]()
                {
        QStringList filters = pattern.split(';', Qt::SkipEmptyParts);
        for (QString& f : filters)
        {
            f = f.trimmed();
        }
        if (filters.isEmpty())
        {
            filters << "*";
        }

        QDirIterator::IteratorFlags flags = includeSubDirs
            ? QDirIterator::Subdirectories
            : QDirIterator::NoIteratorFlags;

        QDirIterator it(dirPath, filters,
                        QDir::Files | QDir::Hidden | QDir::System,
                        flags);

        Qt::CaseSensitivity cs = caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;

        while (it.hasNext())
        {
            if (m_cancelSearch.load())
            {
                break;
            }

            QString filePath = it.next();
            QFileInfo info(filePath);

            if (!contentQuery.isEmpty())
            {
                QFile file(filePath);
                if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
                {
                    continue;
                }

                bool matched = false;
                QTextStream in(&file);
                while (!in.atEnd())
                {
                    if (m_cancelSearch.load())
                    {
                        break;
                    }
                    QString line = in.readLine();
                    if (line.contains(contentQuery, cs))
                    {
                        matched = true;
                        break;
                    }
                }
                if (!matched)
                {
                    continue;
                }
            }

            QString name = info.fileName();
            QString folder = info.absolutePath();
            qint64 size = info.size();
            QString modified = info.lastModified().toString("dd.MM.yyyy HH:mm");

            QMetaObject::invokeMethod(this, [this, filePath, name, folder, size, modified]()
            {
                QTreeWidgetItem* item = new QTreeWidgetItem(m_resultTree);
                item->setText(0, name);
                item->setText(1, folder);
                item->setText(2, QString("%1 B").arg(size));
                item->setText(3, modified);
                item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
                item->setData(0, Qt::UserRole, filePath);
            }, Qt::QueuedConnection);
        }

        bool wasCancelled = m_cancelSearch.load();
        QMetaObject::invokeMethod(this, [this, wasCancelled]()
        {
            m_isSearching.store(false);
            m_searchBtn->setEnabled(true);
            m_stopBtn->setEnabled(false);
            int count = m_resultTree->topLevelItemCount();
            if (wasCancelled)
            {
                m_statusLabel->setText(tr("Search aborted (%1 files found).").arg(count));
            }
            else
            {
                m_statusLabel->setText(tr("%1 file(s) found.").arg(count));
            }
        }, Qt::QueuedConnection); })
        .detach();
}

void SearchDialog::onStopClicked()
{
    m_cancelSearch.store(true);
}

void SearchDialog::onItemActivated(QTreeWidgetItem *item, int column)
{
    Q_UNUSED(column);
    if (!item)
    {
        return;
    }

    m_selectedFilePath = item->data(0, Qt::UserRole).toString();
    accept();
}
