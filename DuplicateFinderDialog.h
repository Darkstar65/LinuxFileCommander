#pragma once

#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QString>
#include <QTreeWidget>
#include <atomic>

class DuplicateFinderDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DuplicateFinderDialog(const QString& startDir, QWidget* parent = nullptr);
    ~DuplicateFinderDialog() override;

private slots:
    void onStartScan();
    void onStopScan();
    void onSelectDuplicates();
    void onDeleteSelected();

private:
    void setupUi();
    QString computeFileHash(const QString& filePath) const;

    QString m_startDir;
    std::atomic<bool> m_scanning;
    std::atomic<bool> m_cancelRequested;

    QLineEdit* m_dirEdit;
    QCheckBox* m_subDirsCheck;
    QCheckBox* m_ignoreEmptyCheck;
    QTreeWidget* m_tree;
    QProgressBar* m_progressBar;
    QLabel* m_statusLabel;

    QPushButton* m_scanBtn;
    QPushButton* m_stopBtn;
    QPushButton* m_selectDupBtn;
    QPushButton* m_deleteBtn;
    QPushButton* m_closeBtn;
};

