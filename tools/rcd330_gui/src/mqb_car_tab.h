#pragma once

#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QWidget>

class MqbCarTab : public QWidget {
    Q_OBJECT

public:
    explicit MqbCarTab(QWidget *parent = nullptr);
    void resetForReboot();

signals:
    void commandRequested(const QString &cmd);

private:
    void emitClimate();
    void setFpaVisual(int mode);
    void updateTempLabel(QLabel *lbl, int c2);

    /* Driving Data (LSG 0x0F) */
    QSlider *m_rangeSlider = nullptr;
    QLabel *m_rangeVal = nullptr;
    QSlider *m_consSlider = nullptr;
    QLabel *m_consVal = nullptr;
    QComboBox *m_tripBankCombo = nullptr;
    QSpinBox *m_tripDistSpin = nullptr;
    QSpinBox *m_tripTimeSpin = nullptr;
    QSpinBox *m_tripSpdSpin = nullptr;
    QPushButton *m_tripApplyBtn = nullptr;
    QPushButton *m_liveDriveBtn = nullptr;

    /* Start-Stop (LSG 0x27) */
    QComboBox *m_ssCombo = nullptr;

    /* Climate & Seat Heaters (LSG 0x01 / 0x02) */
    QSlider *m_climFlSlider = nullptr;
    QLabel *m_climFlVal = nullptr;
    QSlider *m_climFrSlider = nullptr;
    QLabel *m_climFrVal = nullptr;
    QSlider *m_climFanSlider = nullptr;
    QLabel *m_climFanVal = nullptr;
    QPushButton *m_climAutoBtn = nullptr;
    QPushButton *m_climAcBtn = nullptr;
    QPushButton *m_climSyncBtn = nullptr;
    QPushButton *m_climAuxBtn = nullptr;
    QComboBox *m_seatLCombo = nullptr;
    QComboBox *m_seatRCombo = nullptr;

    /* Driving Profile / FPA (LSG 0x17) */
    struct FpaBtnEntry {
        QPushButton *btn;
        int mode;
    };
    FpaBtnEntry m_fpaBtns[5] = {};
};
