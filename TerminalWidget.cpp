#include "TerminalWidget.h"

#include <QDir>
#include <QFont>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QRegularExpression>
#include <QScrollBar>
#include <QVBoxLayout>

TerminalWidget::TerminalWidget(QWidget *parent)
    : QWidget(parent), m_workingDir(QDir::homePath()), m_process(nullptr), m_historyIndex(-1)
{
    setupUi();
}

TerminalWidget::~TerminalWidget()
{
    if (m_process && m_process->state() != QProcess::NotRunning)
    {
        m_process->kill();
        m_process->waitForFinished(1000);
    }
}

void TerminalWidget::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    m_outputEdit = new QPlainTextEdit(this);
    m_outputEdit->setReadOnly(true);
    m_outputEdit->setMaximumBlockCount(3000);
    QFont monoFont("Monospace", 9);
    monoFont.setStyleHint(QFont::TypeWriter);
    m_outputEdit->setFont(monoFont);
    m_outputEdit->setStyleSheet(
        "QPlainTextEdit {"
        "  background-color: #1e1e1e;"
        "  color: #f0f0f0;"
        "  border: 1px solid #3f3f46;"
        "}");
    mainLayout->addWidget(m_outputEdit, 1);

    QHBoxLayout *inputLayout = new QHBoxLayout();
    inputLayout->setSpacing(4);

    m_promptLabel = new QLabel(m_workingDir + " $", this);
    m_promptLabel->setStyleSheet("font-weight: bold; font-family: monospace;");

    m_inputEdit = new QLineEdit(this);
    m_inputEdit->setPlaceholderText(tr("Enter command (e.g. ls -la, git status, df -h)..."));
    m_inputEdit->installEventFilter(this);

    m_runBtn = new QPushButton(tr("Run"), this);
    m_stopBtn = new QPushButton(tr("Ctrl+C"), this);
    m_stopBtn->setEnabled(false);
    m_clearBtn = new QPushButton(tr("Clear"), this);

    inputLayout->addWidget(m_promptLabel);
    inputLayout->addWidget(m_inputEdit, 1);
    inputLayout->addWidget(m_runBtn);
    inputLayout->addWidget(m_stopBtn);
    inputLayout->addWidget(m_clearBtn);

    mainLayout->addLayout(inputLayout);

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);

    connect(m_inputEdit, &QLineEdit::returnPressed, this, &TerminalWidget::onExecuteCommand);
    connect(m_runBtn, &QPushButton::clicked, this, &TerminalWidget::onExecuteCommand);
    connect(m_stopBtn, &QPushButton::clicked, this, &TerminalWidget::onStopCommand);
    connect(m_clearBtn, &QPushButton::clicked, this, &TerminalWidget::onClearOutput);

    connect(m_process, &QProcess::readyReadStandardOutput, this, &TerminalWidget::onProcessOutput);
    connect(m_process, &QProcess::readyReadStandardError, this, &TerminalWidget::onProcessOutput);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &TerminalWidget::onProcessFinished);
}

void TerminalWidget::setWorkingDirectory(const QString &dir)
{
    if (!dir.isEmpty() && QDir(dir).exists())
    {
        m_workingDir = dir;
        m_promptLabel->setText(m_workingDir + " $");
    }
}

bool TerminalWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_inputEdit && event->type() == QEvent::KeyPress)
    {
        QKeyEvent *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_C && (ke->modifiers() & Qt::ControlModifier))
        {
            if (m_process && m_process->state() != QProcess::NotRunning)
            {
                onStopCommand();
                return true;
            }
        }
        else if (ke->key() == Qt::Key_Up)
        {
            if (m_inputEdit->echoMode() == QLineEdit::Normal && !m_history.isEmpty() && m_historyIndex > 0)
            {
                m_historyIndex--;
                m_inputEdit->setText(m_history.at(m_historyIndex));
            }
            return true;
        }
        else if (ke->key() == Qt::Key_Down)
        {
            if (m_inputEdit->echoMode() == QLineEdit::Normal && !m_history.isEmpty())
            {
                if (m_historyIndex < m_history.size() - 1)
                {
                    m_historyIndex++;
                    m_inputEdit->setText(m_history.at(m_historyIndex));
                }
                else
                {
                    m_historyIndex = m_history.size();
                    m_inputEdit->clear();
                }
            }
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void TerminalWidget::onExecuteCommand()
{
    // Falls bereits ein Prozess läuft (z. B. sudo-Passwortabfrage oder Rückfrage [J/n]),
    // die Eingabe direkt an stdin des laufenden Prozesses senden!
    if (m_process->state() != QProcess::NotRunning)
    {
        QString input = m_inputEdit->text();
        if (m_inputEdit->echoMode() == QLineEdit::Password)
        {
            m_outputEdit->appendPlainText("********");
        }
        else
        {
            m_outputEdit->appendPlainText(input);
        }

        m_process->write((input + "\n").toUtf8());
        m_inputEdit->clear();
        m_inputEdit->setEchoMode(QLineEdit::Normal);
        m_inputEdit->setPlaceholderText(tr("Enter command (e.g. ls -la, git status, df -h)..."));
        return;
    }

    QString cmd = m_inputEdit->text().trimmed();
    if (cmd.isEmpty())
    {
        return;
    }

    m_history.append(cmd);
    m_historyIndex = m_history.size();
    m_inputEdit->clear();

    m_outputEdit->appendPlainText(QString("%1 $ %2").arg(m_workingDir, cmd));

    if (cmd == "clear")
    {
        m_outputEdit->clear();
        return;
    }

    if (cmd == "cd" || cmd.startsWith("cd "))
    {
        QString target = cmd.mid(2).trimmed();
        if (target.isEmpty() || target == "~")
        {
            target = QDir::homePath();
        }
        else if (target.startsWith("~/"))
        {
            target = QDir::homePath() + target.mid(1);
        }

        QDir newDir(m_workingDir);
        if (newDir.cd(target))
        {
            setWorkingDirectory(newDir.canonicalPath());
        }
        else
        {
            m_outputEdit->appendPlainText(tr("cd: %1: No such file or directory").arg(target));
        }
        return;
    }

    // sudo automatisch mit -S ausführen, damit Passwörter über stdin gelesen werden können
    QString execCmd = cmd;
    static QRegularExpression sudoRegex(R"((^|&&|\|\||;)\s*sudo\s+)");
    execCmd.replace(sudoRegex, R"(\1 sudo -S )");
    execCmd = execCmd.trimmed();

    m_runBtn->setEnabled(false);
    m_stopBtn->setEnabled(true);
    m_inputEdit->setEnabled(true);
    m_inputEdit->setEchoMode(QLineEdit::Normal);
    m_inputEdit->setFocus();

    m_process->setWorkingDirectory(m_workingDir);
    m_process->start("/bin/bash", {"-c", execCmd});
}

void TerminalWidget::onStopCommand()
{
    if (m_process && m_process->state() != QProcess::NotRunning)
    {
        m_outputEdit->appendPlainText("^C");
        m_process->kill();
    }
    m_inputEdit->setEchoMode(QLineEdit::Normal);
    m_inputEdit->setPlaceholderText(tr("Enter command (e.g. ls -la, git status, df -h)..."));
}

void TerminalWidget::onClearOutput()
{
    m_outputEdit->clear();
}

void TerminalWidget::onProcessOutput()
{
    QByteArray data = m_process->readAll();
    if (!data.isEmpty())
    {
        QString text = QString::fromLocal8Bit(data);
        m_outputEdit->moveCursor(QTextCursor::End);
        m_outputEdit->insertPlainText(text);
        m_outputEdit->verticalScrollBar()->setValue(m_outputEdit->verticalScrollBar()->maximum());

        QString lower = text.toLower();
        if (lower.contains("password") || lower.contains("passwort") || lower.contains("passphrase"))
        {
            m_inputEdit->setEchoMode(QLineEdit::Password);
            m_inputEdit->setPlaceholderText(tr("Enter password..."));
            m_inputEdit->setFocus();
        }
    }
}

void TerminalWidget::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    Q_UNUSED(exitCode);
    Q_UNUSED(status);
    m_runBtn->setEnabled(true);
    m_stopBtn->setEnabled(false);
    m_inputEdit->setEnabled(true);
    m_inputEdit->setEchoMode(QLineEdit::Normal);
    m_inputEdit->setPlaceholderText(tr("Enter command (e.g. ls -la, git status, df -h)..."));
    m_inputEdit->setFocus();
    emit commandFinished();
}

void TerminalWidget::focusInput()
{
    if (m_inputEdit)
    {
        m_inputEdit->setFocus();
    }
}