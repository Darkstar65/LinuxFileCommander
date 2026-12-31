#include "ShutdownTimerDialog.h"

#include <QDateTime>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QProcess>
#include <QTime>
#include <QVBoxLayout>

ShutdownTimerDialog::ShutdownTimerDialog(QWidget *parent)
    : QDialog(parent), m_remainingSeconds(0)
{
    setWindowTitle(tr("Shutdown Timer"));
    resize(420, 280);

    setupUi();

    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &ShutdownTimerDialog::onTick);
}

void ShutdownTimerDialog::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);

    QGroupBox *modeGroup = new QGroupBox(tr("Schedule"), this);
    QVBoxLayout *modeLayout = new QVBoxLayout(modeGroup);

    m_countdownRadio = new QRadioButton(tr("Shutdown after countdown:"), this);
    m_countdownRadio->setChecked(true);

    QHBoxLayout *cdLayout = new QHBoxLayout();
    m_hoursSpin = new QSpinBox(this);
    m_hoursSpin->setRange(0, 48);
    m_hoursSpin->setValue(1);
    m_minutesSpin = new QSpinBox(this);
    m_minutesSpin->setRange(0, 59);
    m_minutesSpin->setValue(0);

    cdLayout->addSpacing(20);
    cdLayout->addWidget(new QLabel(tr("Hours:"), this));
    cdLayout->addWidget(m_hoursSpin);
    cdLayout->addWidget(new QLabel(tr("Minutes:"), this));
    cdLayout->addWidget(m_minutesSpin);
    cdLayout->addStretch(1);

    m_timeRadio = new QRadioButton(tr("Shutdown at specific time:"), this);
    QHBoxLayout *timeLayout = new QHBoxLayout();
    m_timeEdit = new QTimeEdit(QTime::currentTime().addSecs(3600), this);
    m_timeEdit->setDisplayFormat("HH:mm");
    timeLayout->addSpacing(20);
    timeLayout->addWidget(m_timeEdit);
    timeLayout->addStretch(1);

    modeLayout->addWidget(m_countdownRadio);
    modeLayout->addLayout(cdLayout);
    modeLayout->addWidget(m_timeRadio);
    modeLayout->addLayout(timeLayout);

    mainLayout->addWidget(modeGroup);

    QFormLayout *actionLayout = new QFormLayout();
    m_actionCombo = new QComboBox(this);
    m_actionCombo->addItem(tr("Power Off"), "poweroff");
    m_actionCombo->addItem(tr("Reboot"), "reboot");
    m_actionCombo->addItem(tr("Suspend"), "suspend");
    actionLayout->addRow(tr("Action:"), m_actionCombo);
    mainLayout->addLayout(actionLayout);

    m_statusLabel = new QLabel(tr("Timer inactive"), this);
    m_statusLabel->setStyleSheet("font-weight: bold;");
    mainLayout->addWidget(m_statusLabel);

    QHBoxLayout *btnLayout = new QHBoxLayout();
    m_startBtn = new QPushButton(tr("Start Timer"), this);
    m_cancelBtn = new QPushButton(tr("Cancel Timer"), this);
    m_cancelBtn->setEnabled(false);
    m_closeBtn = new QPushButton(tr("Close"), this);

    btnLayout->addWidget(m_startBtn);
    btnLayout->addWidget(m_cancelBtn);
    btnLayout->addStretch(1);
    btnLayout->addWidget(m_closeBtn);

    mainLayout->addLayout(btnLayout);

    connect(m_startBtn, &QPushButton::clicked, this, &ShutdownTimerDialog::onStartTimer);
    connect(m_cancelBtn, &QPushButton::clicked, this, &ShutdownTimerDialog::onCancelTimer);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::hide);
}

void ShutdownTimerDialog::onStartTimer()
{
    if (m_countdownRadio->isChecked())
    {
        m_remainingSeconds = m_hoursSpin->value() * 3600 + m_minutesSpin->value() * 60;
    }
    else
    {
        QDateTime now = QDateTime::currentDateTime();
        QDateTime target(now.date(), m_timeEdit->time());
        if (target <= now)
        {
            target = target.addDays(1);
        }
        m_remainingSeconds = static_cast<int>(now.secsTo(target));
    }

    if (m_remainingSeconds <= 0)
    {
        QMessageBox::warning(this, tr("Notice"), tr("Please choose a time in the future."));
        return;
    }

    m_startBtn->setEnabled(false);
    m_cancelBtn->setEnabled(true);
    updateStatusLabel();
    m_timer->start();
}

void ShutdownTimerDialog::onCancelTimer()
{
    m_timer->stop();
    m_remainingSeconds = 0;
    m_startBtn->setEnabled(true);
    m_cancelBtn->setEnabled(false);
    m_statusLabel->setText(tr("Timer cancelled."));
}

void ShutdownTimerDialog::onTick()
{
    m_remainingSeconds--;
    if (m_remainingSeconds <= 0)
    {
        m_timer->stop();
        executeSystemAction();
        return;
    }
    updateStatusLabel();
}

void ShutdownTimerDialog::updateStatusLabel()
{
    int h = m_remainingSeconds / 3600;
    int m = (m_remainingSeconds % 3600) / 60;
    int s = m_remainingSeconds % 60;

    QString formatted = QString("%1:%2:%3")
                            .arg(h, 2, 10, QChar('0'))
                            .arg(m, 2, 10, QChar('0'))
                            .arg(s, 2, 10, QChar('0'));

    m_statusLabel->setText(tr("Remaining time: %1").arg(formatted));
}

void ShutdownTimerDialog::executeSystemAction()
{
    QString action = m_actionCombo->currentData().toString();
    QProcess::startDetached("systemctl", {action});
}
