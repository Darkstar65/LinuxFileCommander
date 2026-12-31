#pragma once

#include <QComboBox>
#include <QDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QString>

class NetworkConnectDialog : public QDialog
{
    Q_OBJECT

public:
    explicit NetworkConnectDialog(QWidget* parent = nullptr);

    QString connectedLocalPath() const;

private slots:
    void onProtocolChanged(int index);
    void onConnectClicked();
    void onSaveBookmark();
    void onDeleteBookmark();
    void onBookmarkDoubleClicked(QListWidgetItem* item);
    void onUnmountSelected();

private:
    void setupUi();
    void loadBookmarks();
    void saveBookmarks();
    void refreshMountedShares();
    QString buildUri() const;
    QString findGvfsMountPath(const QString& protocol, const QString& host, const QString& share) const;

    QString m_connectedLocalPath;

    QComboBox* m_protocolCombo;
    QLineEdit* m_hostEdit;
    QSpinBox* m_portSpin;
    QLineEdit* m_userEdit;
    QLineEdit* m_shareEdit;

    QListWidget* m_bookmarkList;
    QListWidget* m_mountedList;

    QPushButton* m_connectBtn;
    QPushButton* m_saveBtn;
    QPushButton* m_deleteBtn;
    QPushButton* m_unmountBtn;
    QPushButton* m_closeBtn;
};

