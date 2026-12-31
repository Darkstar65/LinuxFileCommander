#pragma once

#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QSqlDatabase>
#include <QTableWidget>
#include <QTextEdit>

class AddressBookDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AddressBookDialog(QWidget* parent = nullptr);
    ~AddressBookDialog() override;

private slots:
    void onSearchTextChanged(const QString& text);
    void onSelectionChanged();
    void onNewEntry();
    void onSaveEntry();
    void onDeleteEntry();
    void onClearFields();

private:
    void setupUi();
    bool initDatabase();
    void loadContacts(const QString& filter = QString());

    QSqlDatabase m_db;
    int m_currentId;

    QLineEdit* m_searchEdit;
    QTableWidget* m_table;

    QLineEdit* m_firstNameEdit;
    QLineEdit* m_lastNameEdit;
    QLineEdit* m_streetEdit;
    QLineEdit* m_zipEdit;
    QLineEdit* m_cityEdit;
    QLineEdit* m_phoneEdit;
    QLineEdit* m_mobileEdit;
    QLineEdit* m_emailEdit;
    QTextEdit* m_notesEdit;

    QPushButton* m_newBtn;
    QPushButton* m_saveBtn;
    QPushButton* m_deleteBtn;
    QPushButton* m_closeBtn;
};

