#pragma once

#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QString>
#include <QTreeWidget>
#include <atomic>

class SearchDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SearchDialog(const QString& startDir,
                          const QString& initialPattern = QString(),
                          QWidget* parent = nullptr);
    ~SearchDialog() override;

    QString selectedFilePath() const;

private slots:
    void onSearchClicked();
    void onStopClicked();
    void onItemActivated(QTreeWidgetItem* item, int column);

private:
    void setupUi(const QString& startDir, const QString& initialPattern);

    QString m_selectedFilePath;
    std::atomic<bool> m_cancelSearch;
    std::atomic<bool> m_isSearching;

    QLineEdit* m_dirEdit;
    QLineEdit* m_patternEdit;
    QLineEdit* m_contentEdit;
    QCheckBox* m_subDirsCheck;
    QCheckBox* m_caseSensitiveCheck;
    QTreeWidget* m_resultTree;
    QLabel* m_statusLabel;
    QPushButton* m_searchBtn;
    QPushButton* m_stopBtn;
    QPushButton* m_openBtn;
    QPushButton* m_closeBtn;
};

