#pragma once

#include <QEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QWidget>

class TerminalWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TerminalWidget(QWidget *parent = nullptr);
    ~TerminalWidget() override;

    void setWorkingDirectory(const QString &dir);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onExecuteCommand();
    void onStopCommand();
    void onClearOutput();
    void onProcessOutput();
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);

signals:
    void commandFinished();

private:
    void setupUi();

    QString m_workingDir;
    QProcess *m_process;

    QLabel *m_promptLabel;
    QLineEdit *m_inputEdit;
    QPushButton *m_runBtn;
    QPushButton *m_stopBtn;
    QPushButton *m_clearBtn;
    QPlainTextEdit *m_outputEdit;

    QStringList m_history;
    int m_historyIndex;

public:
    void focusInput();
};
