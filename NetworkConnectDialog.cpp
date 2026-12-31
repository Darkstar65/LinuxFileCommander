#include "NetworkConnectDialog.h"

#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>

NetworkConnectDialog::NetworkConnectDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Connect Network Drive / SFTP"));
    resize(680, 520);

    setupUi();
    loadBookmarks();
    refreshMountedShares();
}

QString NetworkConnectDialog::connectedLocalPath() const
{
    return m_connectedLocalPath;
}

void NetworkConnectDialog::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(8);

    QGroupBox *connGroup = new QGroupBox(tr("New Connection"), this);
    QFormLayout *formLayout = new QFormLayout(connGroup);
    formLayout->setSpacing(6);

    m_protocolCombo = new QComboBox(this);
    m_protocolCombo->addItem(tr("SFTP (SSH File Transfer)"), "sftp");
    m_protocolCombo->addItem(tr("SMB / CIFS (Windows / NAS Share)"), "smb");
    m_protocolCombo->addItem(tr("FTP (File Transfer)"), "ftp");

    QHBoxLayout *hostPortLayout = new QHBoxLayout();
    m_hostEdit = new QLineEdit(this);
    m_hostEdit->setPlaceholderText(tr("e.g. 192.168.178.10 or nas.local"));
    m_portSpin = new QSpinBox(this);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(22);
    m_portSpin->setMaximumWidth(85);
    hostPortLayout->addWidget(m_hostEdit, 1);
    hostPortLayout->addWidget(new QLabel("Port:", this));
    hostPortLayout->addWidget(m_portSpin);

    m_userEdit = new QLineEdit(this);
    m_userEdit->setPlaceholderText(tr("Optional (e.g. andy)"));

    m_shareEdit = new QLineEdit(this);
    m_shareEdit->setPlaceholderText(tr("For SMB share name (e.g. Data), for SFTP optional start path"));

    formLayout->addRow(tr("Protocol:"), m_protocolCombo);
    formLayout->addRow(tr("Server / IP:"), hostPortLayout);
    formLayout->addRow(tr("Username:"), m_userEdit);
    formLayout->addRow(tr("Share / Path:"), m_shareEdit);

    QHBoxLayout *actionRow = new QHBoxLayout();
    m_connectBtn = new QPushButton(tr("Connect"), this);
    m_connectBtn->setDefault(true);
    m_saveBtn = new QPushButton(tr("Save Bookmark"), this);
    actionRow->addWidget(m_connectBtn);
    actionRow->addWidget(m_saveBtn);
    actionRow->addStretch(1);
    formLayout->addRow("", actionRow);

    mainLayout->addWidget(connGroup);

    QHBoxLayout *listsLayout = new QHBoxLayout();

    QGroupBox *bookmarkGroup = new QGroupBox(tr("Saved Connections"), this);
    QVBoxLayout *bmLayout = new QVBoxLayout(bookmarkGroup);
    m_bookmarkList = new QListWidget(this);
    m_deleteBtn = new QPushButton(tr("Delete Bookmark"), this);
    bmLayout->addWidget(m_bookmarkList, 1);
    bmLayout->addWidget(m_deleteBtn);

    QGroupBox *mountedGroup = new QGroupBox(tr("Active Network Drives (GVFS)"), this);
    QVBoxLayout *mtLayout = new QVBoxLayout(mountedGroup);
    m_mountedList = new QListWidget(this);
    m_unmountBtn = new QPushButton(tr("Disconnect"), this);
    mtLayout->addWidget(m_mountedList, 1);
    mtLayout->addWidget(m_unmountBtn);

    listsLayout->addWidget(bookmarkGroup, 1);
    listsLayout->addWidget(mountedGroup, 1);
    mainLayout->addLayout(listsLayout, 1);

    QHBoxLayout *bottomLayout = new QHBoxLayout();
    bottomLayout->addStretch(1);
    m_closeBtn = new QPushButton(tr("Close"), this);
    bottomLayout->addWidget(m_closeBtn);
    mainLayout->addLayout(bottomLayout);

    connect(m_protocolCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &NetworkConnectDialog::onProtocolChanged);
    connect(m_connectBtn, &QPushButton::clicked, this, &NetworkConnectDialog::onConnectClicked);
    connect(m_saveBtn, &QPushButton::clicked, this, &NetworkConnectDialog::onSaveBookmark);
    connect(m_deleteBtn, &QPushButton::clicked, this, &NetworkConnectDialog::onDeleteBookmark);
    connect(m_bookmarkList, &QListWidget::itemDoubleClicked,
            this, &NetworkConnectDialog::onBookmarkDoubleClicked);
    connect(m_mountedList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item)
            {
        if (item)
        {
            m_connectedLocalPath = item->data(Qt::UserRole).toString();
            accept();
        } });
    connect(m_unmountBtn, &QPushButton::clicked, this, &NetworkConnectDialog::onUnmountSelected);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::reject);
}

void NetworkConnectDialog::onProtocolChanged(int index)
{
    QString proto = m_protocolCombo->itemData(index).toString();
    if (proto == "sftp")
    {
        m_portSpin->setValue(22);
    }
    else if (proto == "smb")
    {
        m_portSpin->setValue(445);
    }
    else if (proto == "ftp")
    {
        m_portSpin->setValue(21);
    }
}

QString NetworkConnectDialog::buildUri() const
{
    QString proto = m_protocolCombo->currentData().toString();
    QString host = m_hostEdit->text().trimmed();
    QString user = m_userEdit->text().trimmed();
    QString share = m_shareEdit->text().trimmed();
    int port = m_portSpin->value();

    QString uri = proto + "://";
    if (!user.isEmpty())
    {
        uri += user + "@";
    }
    uri += host;

    bool isDefaultPort = (proto == "sftp" && port == 22) ||
                         (proto == "smb" && port == 445) ||
                         (proto == "ftp" && port == 21);
    if (!isDefaultPort)
    {
        uri += QString(":%1").arg(port);
    }

    if (!share.isEmpty())
    {
        if (!share.startsWith('/'))
        {
            uri += "/";
        }
        uri += share;
    }

    return uri;
}

QString NetworkConnectDialog::findGvfsMountPath(const QString &protocol, const QString &host, const QString &share) const
{
    QString runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    QDir gvfsDir(runtimeDir + "/gvfs");
    if (!gvfsDir.exists())
    {
        return QString();
    }

    const QFileInfoList entries = gvfsDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo &info : entries)
    {
        QString name = info.fileName();
        if (name.contains(protocol, Qt::CaseInsensitive) && name.contains(host, Qt::CaseInsensitive))
        {
            QString basePath = info.absoluteFilePath();
            if (protocol == "sftp" && !share.isEmpty())
            {
                QString sub = share.startsWith('/') ? basePath + share : basePath + "/" + share;
                if (QDir(sub).exists())
                {
                    return sub;
                }
            }
            return basePath;
        }
    }
    return QString();
}

void NetworkConnectDialog::onConnectClicked()
{
    QString host = m_hostEdit->text().trimmed();
    if (host.isEmpty())
    {
        QMessageBox::warning(this, tr("Notice"), tr("Please enter a server address or IP."));
        m_hostEdit->setFocus();
        return;
    }

    QString proto = m_protocolCombo->currentData().toString();
    QString share = m_shareEdit->text().trimmed();
    QString uri = buildUri();

    m_connectBtn->setEnabled(false);
    m_connectBtn->setText(tr("Connecting..."));
    repaint();

    QProcess proc;
    proc.start("gio", {"mount", uri});
    proc.waitForFinished(30000);

    m_connectBtn->setEnabled(true);
    m_connectBtn->setText(tr("Connect"));

    QString errText = QString::fromLocal8Bit(proc.readAllStandardError()).trimmed();
    QString localPath = findGvfsMountPath(proto, host, share);

    if (!localPath.isEmpty())
    {
        m_connectedLocalPath = localPath;
        accept();
        return;
    }

    if (proc.exitCode() != 0 && !errText.contains("already mounted", Qt::CaseInsensitive))
    {
        QMessageBox::warning(this, tr("Connection failed"),
                             tr("Could not connect to '%1':\n\n%2").arg(uri, errText));
        return;
    }

    refreshMountedShares();
    QMessageBox::information(this, tr("Connected"),
                             tr("The network share has been mounted. Double-click it in the list below to open."));
}

void NetworkConnectDialog::onSaveBookmark()
{
    QString host = m_hostEdit->text().trimmed();
    if (host.isEmpty())
    {
        QMessageBox::warning(this, tr("Notice"), tr("Please enter a server address first."));
        return;
    }

    QString uri = buildUri();
    for (int i = 0; i < m_bookmarkList->count(); ++i)
    {
        if (m_bookmarkList->item(i)->text() == uri)
        {
            return;
        }
    }

    m_bookmarkList->addItem(uri);
    saveBookmarks();
}

void NetworkConnectDialog::onDeleteBookmark()
{
    QListWidgetItem *item = m_bookmarkList->currentItem();
    if (!item)
    {
        return;
    }

    delete m_bookmarkList->takeItem(m_bookmarkList->row(item));
    saveBookmarks();
}

void NetworkConnectDialog::onBookmarkDoubleClicked(QListWidgetItem *item)
{
    if (!item)
    {
        return;
    }

    QString uri = item->text();
    int protoEnd = uri.indexOf("://");
    if (protoEnd < 0)
    {
        return;
    }

    QString proto = uri.left(protoEnd);
    QString rest = uri.mid(protoEnd + 3);

    QString user;
    int atPos = rest.indexOf('@');
    if (atPos >= 0)
    {
        user = rest.left(atPos);
        rest = rest.mid(atPos + 1);
    }

    QString share;
    int slashPos = rest.indexOf('/');
    if (slashPos >= 0)
    {
        share = rest.mid(slashPos + 1);
        rest = rest.left(slashPos);
    }

    int port = (proto == "sftp") ? 22 : (proto == "smb" ? 445 : 21);
    int colonPos = rest.indexOf(':');
    if (colonPos >= 0)
    {
        port = rest.mid(colonPos + 1).toInt();
        rest = rest.left(colonPos);
    }

    int idx = m_protocolCombo->findData(proto);
    if (idx >= 0)
    {
        m_protocolCombo->setCurrentIndex(idx);
    }
    m_hostEdit->setText(rest);
    m_portSpin->setValue(port);
    m_userEdit->setText(user);
    m_shareEdit->setText(share);
    onConnectClicked();
}
void NetworkConnectDialog::refreshMountedShares()
{
    m_mountedList->clear();
    QString runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    QDir gvfsDir(runtimeDir + "/gvfs");
    if (!gvfsDir.exists())
    {
        return;
    }
    const QFileInfoList entries = gvfsDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo &info : entries)
    {
        QListWidgetItem *item = new QListWidgetItem(info.fileName(), m_mountedList);
        item->setData(Qt::UserRole, info.absoluteFilePath());
    }
}
void NetworkConnectDialog::onUnmountSelected()
{
    QListWidgetItem *item = m_mountedList->currentItem();
    if (!item)
    {
        return;
    }
    QString mountPath = item->data(Qt::UserRole).toString();
    QProcess::execute("gio", {"mount", "-u", mountPath});
    refreshMountedShares();
}
void NetworkConnectDialog::loadBookmarks()
{
    QSettings settings("LinuxFileCommander", "Network");
    const QStringList list = settings.value("bookmarks").toStringList();
    m_bookmarkList->addItems(list);
}
void NetworkConnectDialog::saveBookmarks()
{
    QStringList list;
    for (int i = 0; i < m_bookmarkList->count(); ++i)
    {
        list.append(m_bookmarkList->item(i)->text());
    }
    QSettings settings("LinuxFileCommander", "Network");
    settings.setValue(tr("bookmarks"), list);
}
