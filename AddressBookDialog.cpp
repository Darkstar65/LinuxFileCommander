#include "AddressBookDialog.h"

#include <QDir>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVBoxLayout>

AddressBookDialog::AddressBookDialog(QWidget *parent)
    : QDialog(parent), m_currentId(-1)
{
    setWindowTitle(tr("Address Book"));
    resize(920, 560);

    setupUi();

    if (initDatabase())
    {
        loadContacts();
    }
}

AddressBookDialog::~AddressBookDialog()
{
    QString connName = m_db.connectionName();
    m_db = QSqlDatabase();
    if (!connName.isEmpty())
    {
        QSqlDatabase::removeDatabase(connName);
    }
}

void AddressBookDialog::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(8);

    QHBoxLayout *searchLayout = new QHBoxLayout();
    searchLayout->addWidget(new QLabel(tr("Search:"), this));
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(tr("Filter by name, city, phone or email..."));
    searchLayout->addWidget(m_searchEdit, 1);
    mainLayout->addLayout(searchLayout);

    QHBoxLayout *contentLayout = new QHBoxLayout();
    contentLayout->setSpacing(10);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(5);
    m_table->setHorizontalHeaderLabels({tr("Last Name"), tr("First Name"), tr("City"), tr("Phone"), tr("Email")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Interactive);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Interactive);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Interactive);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    contentLayout->addWidget(m_table, 3);

    QGroupBox *formGroup = new QGroupBox(tr("Contact Details"), this);
    QFormLayout *formLayout = new QFormLayout(formGroup);
    formLayout->setSpacing(6);

    m_firstNameEdit = new QLineEdit(this);
    m_lastNameEdit = new QLineEdit(this);
    m_streetEdit = new QLineEdit(this);
    m_zipEdit = new QLineEdit(this);
    m_cityEdit = new QLineEdit(this);
    m_phoneEdit = new QLineEdit(this);
    m_mobileEdit = new QLineEdit(this);
    m_emailEdit = new QLineEdit(this);
    m_notesEdit = new QTextEdit(this);
    m_notesEdit->setMaximumHeight(90);

    QHBoxLayout *cityLayout = new QHBoxLayout();
    m_zipEdit->setMaximumWidth(90);
    m_zipEdit->setPlaceholderText("PLZ");
    m_cityEdit->setPlaceholderText("Ort");
    cityLayout->addWidget(m_zipEdit);
    cityLayout->addWidget(m_cityEdit, 1);

    formLayout->addRow(tr("First Name:"), m_firstNameEdit);
    formLayout->addRow(tr("Last Name:"), m_lastNameEdit);
    formLayout->addRow(tr("Street / No.:"), m_streetEdit);
    formLayout->addRow(tr("ZIP / City:"), cityLayout);
    formLayout->addRow(tr("Phone:"), m_phoneEdit);
    formLayout->addRow(tr("Mobile:"), m_mobileEdit);
    formLayout->addRow(tr("Email:"), m_emailEdit);
    formLayout->addRow(tr("Notes:"), m_notesEdit);

    contentLayout->addWidget(formGroup, 2);
    mainLayout->addLayout(contentLayout, 1);

    QHBoxLayout *buttonLayout = new QHBoxLayout();
    m_newBtn = new QPushButton(tr("Neu"), this);
    m_saveBtn = new QPushButton(tr("Save"), this);
    m_deleteBtn = new QPushButton(tr("Delete"), this);
    m_closeBtn = new QPushButton(tr("Close"), this);

    buttonLayout->addWidget(m_newBtn);
    buttonLayout->addWidget(m_saveBtn);
    buttonLayout->addWidget(m_deleteBtn);
    buttonLayout->addStretch(1);
    buttonLayout->addWidget(m_closeBtn);

    mainLayout->addLayout(buttonLayout);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &AddressBookDialog::onSearchTextChanged);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &AddressBookDialog::onSelectionChanged);
    connect(m_newBtn, &QPushButton::clicked, this, &AddressBookDialog::onNewEntry);
    connect(m_saveBtn, &QPushButton::clicked, this, &AddressBookDialog::onSaveEntry);
    connect(m_deleteBtn, &QPushButton::clicked, this, &AddressBookDialog::onDeleteEntry);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::accept);
}

bool AddressBookDialog::initDatabase()
{
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir dir(dataDir);
    if (!dir.exists())
    {
        dir.mkpath(".");
    }

    QString dbPath = dir.filePath("addresses.db");
    m_db = QSqlDatabase::addDatabase("QSQLITE", "AddressBookConnection");
    m_db.setDatabaseName(dbPath);

    if (!m_db.open())
    {
        QMessageBox::critical(this, tr("Database Error"),
                              tr("Could not open the SQLite database:\n%1").arg(m_db.lastError().text()));

        return false;
    }

    QSqlQuery query(m_db);
    bool ok = query.exec(
        "CREATE TABLE IF NOT EXISTS contacts ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "first_name TEXT, "
        "last_name TEXT, "
        "street TEXT, "
        "zip TEXT, "
        "city TEXT, "
        "phone TEXT, "
        "mobile TEXT, "
        "email TEXT, "
        "notes TEXT)");

    if (!ok)
    {
        QMessageBox::critical(this, tr("Database Error"),
                              tr("Could not create table:\n%1").arg(query.lastError().text()));

        return false;
    }

    return true;
}

void AddressBookDialog::loadContacts(const QString &filter)
{
    m_table->setRowCount(0);

    QSqlQuery query(m_db);
    if (filter.trimmed().isEmpty())
    {
        query.prepare("SELECT id, last_name, first_name, city, phone, email FROM contacts "
                      "ORDER BY last_name COLLATE NOCASE, first_name COLLATE NOCASE");
    }
    else
    {
        query.prepare("SELECT id, last_name, first_name, city, phone, email FROM contacts "
                      "WHERE first_name LIKE :f OR last_name LIKE :f OR city LIKE :f OR phone LIKE :f OR email LIKE :f "
                      "ORDER BY last_name COLLATE NOCASE, first_name COLLATE NOCASE");
        query.bindValue(":f", "%" + filter.trimmed() + "%");
    }

    if (!query.exec())
    {
        return;
    }

    int row = 0;
    while (query.next())
    {
        m_table->insertRow(row);
        int id = query.value(0).toInt();

        QTableWidgetItem *lastItem = new QTableWidgetItem(query.value(1).toString());
        lastItem->setData(Qt::UserRole, id);

        m_table->setItem(row, 0, lastItem);
        m_table->setItem(row, 1, new QTableWidgetItem(query.value(2).toString()));
        m_table->setItem(row, 2, new QTableWidgetItem(query.value(3).toString()));
        m_table->setItem(row, 3, new QTableWidgetItem(query.value(4).toString()));
        m_table->setItem(row, 4, new QTableWidgetItem(query.value(5).toString()));
        row++;
    }
}

void AddressBookDialog::onSearchTextChanged(const QString &text)
{
    loadContacts(text);
}

void AddressBookDialog::onSelectionChanged()
{
    const auto selected = m_table->selectedItems();
    if (selected.isEmpty())
    {
        return;
    }

    int row = selected.first()->row();
    int id = m_table->item(row, 0)->data(Qt::UserRole).toInt();

    QSqlQuery query(m_db);
    query.prepare("SELECT first_name, last_name, street, zip, city, phone, mobile, email, notes "
                  "FROM contacts WHERE id = :id");
    query.bindValue(":id", id);

    if (query.exec() && query.next())
    {
        m_currentId = id;
        m_firstNameEdit->setText(query.value(0).toString());
        m_lastNameEdit->setText(query.value(1).toString());
        m_streetEdit->setText(query.value(2).toString());
        m_zipEdit->setText(query.value(3).toString());
        m_cityEdit->setText(query.value(4).toString());
        m_phoneEdit->setText(query.value(5).toString());
        m_mobileEdit->setText(query.value(6).toString());
        m_emailEdit->setText(query.value(7).toString());
        m_notesEdit->setPlainText(query.value(8).toString());
    }
}

void AddressBookDialog::onClearFields()
{
    m_currentId = -1;
    m_firstNameEdit->clear();
    m_lastNameEdit->clear();
    m_streetEdit->clear();
    m_zipEdit->clear();
    m_cityEdit->clear();
    m_phoneEdit->clear();
    m_mobileEdit->clear();
    m_emailEdit->clear();
    m_notesEdit->clear();
}

void AddressBookDialog::onNewEntry()
{
    m_table->clearSelection();
    onClearFields();
    m_firstNameEdit->setFocus();
}

void AddressBookDialog::onSaveEntry()
{
    if (m_firstNameEdit->text().trimmed().isEmpty() && m_lastNameEdit->text().trimmed().isEmpty())
    {
        QMessageBox::warning(this, "Hinweis", "Bitte gib mindestens einen Vor- oder Nachnamen ein.");
        return;
    }

    QSqlQuery query(m_db);
    if (m_currentId < 0)
    {
        query.prepare("INSERT INTO contacts (first_name, last_name, street, zip, city, phone, mobile, email, notes) "
                      "VALUES (:fn, :ln, :st, :zip, :city, :ph, :mob, :em, :notes)");
    }
    else
    {
        query.prepare("UPDATE contacts SET first_name = :fn, last_name = :ln, street = :st, zip = :zip, "
                      "city = :city, phone = :ph, mobile = :mob, email = :em, notes = :notes WHERE id = :id");
        query.bindValue(":id", m_currentId);
    }

    query.bindValue(":fn", m_firstNameEdit->text().trimmed());
    query.bindValue(":ln", m_lastNameEdit->text().trimmed());
    query.bindValue(":st", m_streetEdit->text().trimmed());
    query.bindValue(":zip", m_zipEdit->text().trimmed());
    query.bindValue(":city", m_cityEdit->text().trimmed());
    query.bindValue(":ph", m_phoneEdit->text().trimmed());
    query.bindValue(":mob", m_mobileEdit->text().trimmed());
    query.bindValue(":em", m_emailEdit->text().trimmed());
    query.bindValue(":notes", m_notesEdit->toPlainText().trimmed());
    if (!query.exec())
    {
        QMessageBox::critical(this, tr("Error Saving"), query.lastError().text());
        return;
    }
    if (m_currentId < 0)
    {
        m_currentId = query.lastInsertId().toInt();
    }
    loadContacts(m_searchEdit->text());
}
void AddressBookDialog::onDeleteEntry()
{
    if (m_currentId < 0)
    {
        return;
    }
    QMessageBox::StandardButton reply = QMessageBox::question(
        this, tr("Delete Contact"), tr("Are you sure you want to delete this contact?"),
        QMessageBox::Yes | QMessageBox::No);
    if (reply != QMessageBox::Yes)
    {
        return;
    }
    QSqlQuery query(m_db);
    query.prepare("DELETE FROM contacts WHERE id = :id");
    query.bindValue(":id", m_currentId);
    if (query.exec())
    {
        onClearFields();
        loadContacts(m_searchEdit->text());
    }
}
