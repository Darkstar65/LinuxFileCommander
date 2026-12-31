#pragma once

#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QTimeEdit>
#include <QTimer>

class ShutdownTimerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ShutdownTimerDialog(QWidget *parent = nullptr);

private slots:
    void onStartTimer();
    void onCancelTimer();
    void onTick();

private:
    void setupUi();
    void updateStatusLabel();
    void executeSystemAction();

    QTimer *m_timer;
    int m_remainingSeconds;

    QRadioButton *m_countdownRadio;
    QSpinBox *m_hoursSpin;
    QSpinBox *m_minutesSpin;
    QRadioButton *m_timeRadio;
    QTimeEdit *m_timeEdit;
    QComboBox *m_actionCombo;
    QLabel *m_statusLabel;
    QPushButton *m_startBtn;
    QPushButton *m_cancelBtn;
    QPushButton *m_closeBtn;
};
