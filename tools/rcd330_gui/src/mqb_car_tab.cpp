#include "mqb_car_tab.h"

#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QVBoxLayout>

MqbCarTab::MqbCarTab(QWidget *parent) : QWidget(parent) {
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(10, 6, 10, 6);
    root->setSpacing(12);

    /* ==================== LEFT COLUMN ==================== */
    auto *leftCol = new QVBoxLayout();
    leftCol->setSpacing(6);

    /* 1. Driving Data (BCmE / LSG 0x0F) */
    auto *drvBox = new QGroupBox("Driving Data (BCmE / LSG 0x0F)", this);
    auto *drvGrid = new QGridLayout(drvBox);
    drvGrid->setContentsMargins(10, 4, 10, 4);
    drvGrid->setVerticalSpacing(4);
    drvGrid->setHorizontalSpacing(8);

    drvGrid->addWidget(new QLabel("Range", drvBox), 0, 0);
    m_rangeSlider = new QSlider(Qt::Horizontal, drvBox);
    m_rangeSlider->setObjectName("carRangeSlider");
    m_rangeSlider->setRange(0, 1200);
    m_rangeSlider->setValue(520);
    m_rangeVal = new QLabel("520 km", drvBox);
    m_rangeVal->setMinimumWidth(68);
    m_rangeVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    connect(m_rangeSlider, &QSlider::valueChanged, this, [this](int v) {
        m_rangeVal->setText(QString("%1 km").arg(v));
        emit commandRequested(QString("CAR_RANGE %1").arg(v));
    });
    drvGrid->addWidget(m_rangeSlider, 0, 1);
    drvGrid->addWidget(m_rangeVal, 0, 2);

    drvGrid->addWidget(new QLabel("Avg Cons.", drvBox), 1, 0);
    m_consSlider = new QSlider(Qt::Horizontal, drvBox);
    m_consSlider->setObjectName("carConsSlider");
    m_consSlider->setRange(20, 250);
    m_consSlider->setValue(64);
    m_consVal = new QLabel("6.4 L/100", drvBox);
    m_consVal->setMinimumWidth(68);
    m_consVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    connect(m_consSlider, &QSlider::valueChanged, this, [this](int v) {
        m_consVal->setText(QString("%1.%2 L/100").arg(v / 10).arg(v % 10));
    });
    drvGrid->addWidget(m_consSlider, 1, 1);
    drvGrid->addWidget(m_consVal, 1, 2);

    auto *tripRow1 = new QHBoxLayout();
    tripRow1->setSpacing(6);
    m_tripBankCombo = new QComboBox(drvBox);
    m_tripBankCombo->setObjectName("carTripBankCombo");
    m_tripBankCombo->addItem("Since Start", 0);
    m_tripBankCombo->addItem("Long-Term", 1);
    m_tripBankCombo->addItem("Since Refuel", 2);
    m_tripDistSpin = new QSpinBox(drvBox);
    m_tripDistSpin->setObjectName("carTripDistSpin");
    m_tripDistSpin->setRange(0, 9999);
    m_tripDistSpin->setValue(42);
    m_tripDistSpin->setSuffix(" km");
    m_tripTimeSpin = new QSpinBox(drvBox);
    m_tripTimeSpin->setObjectName("carTripTimeSpin");
    m_tripTimeSpin->setRange(0, 9999);
    m_tripTimeSpin->setValue(48);
    m_tripTimeSpin->setSuffix(" m");
    m_tripSpdSpin = new QSpinBox(drvBox);
    m_tripSpdSpin->setObjectName("carTripSpdSpin");
    m_tripSpdSpin->setRange(0, 260);
    m_tripSpdSpin->setValue(53);
    m_tripSpdSpin->setSuffix(" km/h");
    tripRow1->addWidget(m_tripBankCombo);
    tripRow1->addWidget(m_tripDistSpin);
    tripRow1->addWidget(m_tripTimeSpin);
    tripRow1->addWidget(m_tripSpdSpin);
    drvGrid->addLayout(tripRow1, 2, 0, 1, 3);

    auto *tripRow2 = new QHBoxLayout();
    tripRow2->setSpacing(6);
    m_tripApplyBtn = new QPushButton("Apply Trip", drvBox);
    m_tripApplyBtn->setObjectName("carTripApplyBtn");
    connect(m_tripApplyBtn, &QPushButton::clicked, this, [this]() {
        const int bank = m_tripBankCombo->currentData().toInt();
        const int dist10 = m_tripDistSpin->value() * 10;
        const int tmin = m_tripTimeSpin->value();
        const int spd10 = m_tripSpdSpin->value() * 10;
        const int cons10 = m_consSlider->value();
        emit commandRequested(
            QString("CAR_TRIP %1 %2 %3 %4 %5").arg(bank).arg(dist10).arg(tmin).arg(spd10).arg(cons10));
    });
    m_liveDriveBtn = new QPushButton("Live Drive Sim: OFF", drvBox);
    m_liveDriveBtn->setObjectName("carLiveDriveBtn");
    m_liveDriveBtn->setCheckable(true);
    connect(m_liveDriveBtn, &QPushButton::toggled, this, [this](bool on) {
        m_liveDriveBtn->setText(on ? "Live Drive Sim: ON" : "Live Drive Sim: OFF");
        emit commandRequested(QString("CAR_DRIVE %1").arg(on ? 1 : 0));
    });
    tripRow2->addWidget(m_tripApplyBtn);
    tripRow2->addWidget(m_liveDriveBtn);
    drvGrid->addLayout(tripRow2, 3, 0, 1, 3);
    leftCol->addWidget(drvBox);

    /* 2. Start-Stop System (LSG 0x27) */
    auto *stBox = new QGroupBox("Start-Stop & Status (LSG 0x27)", this);
    auto *stGrid = new QGridLayout(stBox);
    stGrid->setContentsMargins(10, 4, 10, 4);
    stGrid->setVerticalSpacing(4);
    stGrid->setHorizontalSpacing(6);

    stGrid->addWidget(new QLabel("Start-Stop", stBox), 0, 0);
    m_ssCombo = new QComboBox(stBox);
    m_ssCombo->setObjectName("carSsCombo");
    /* VW Start-Stop reason codes verified in 5532 HMI 0x3717ac (0x30=Climate/Temp, 0x34=Power high) */
    m_ssCombo->addItem("Available",      QVariant::fromValue(QPair<int, int>(2, 0)));
    m_ssCombo->addItem("Engine Stopped", QVariant::fromValue(QPair<int, int>(1, 0)));
    m_ssCombo->addItem("Temp Too Low",   QVariant::fromValue(QPair<int, int>(4, 48)));
    m_ssCombo->addItem("Battery Low",    QVariant::fromValue(QPair<int, int>(4, 52)));
    m_ssCombo->addItem("OFF",            QVariant::fromValue(QPair<int, int>(3, 0)));
    connect(m_ssCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (idx < 0) return;
        const auto pair = m_ssCombo->itemData(idx).value<QPair<int, int>>();
        emit commandRequested(QString("CAR_SS %1 %2").arg(pair.first).arg(pair.second));
    });
    stGrid->addWidget(m_ssCombo, 0, 1, 1, 3);

    auto *stNote = new QLabel(
        "Stock MQB RCD 330 firmware (5532 / 8.5.9.9) has no Vehicle Status fault-list UI "
        "(Washer / Bulb / Oil / TPMS warnings). Exterior temp uses the Vehicle tab.",
        stBox);
    stNote->setObjectName("carStatusNoteLabel");
    stNote->setWordWrap(true);
    stNote->setStyleSheet("color: #9aa0a6; font-size: 11px;");
    stGrid->addWidget(stNote, 1, 0, 1, 4);
    leftCol->addWidget(stBox);
    leftCol->addStretch(1);

    /* ==================== RIGHT COLUMN ==================== */
    auto *rightCol = new QVBoxLayout();
    rightCol->setSpacing(6);

    /* 3. Service Intervals (SIA / LSG 0x12) */
    auto *svcBox = new QGroupBox("Service Intervals (SIA / LSG 0x12)", this);
    auto *svcRow = new QHBoxLayout(svcBox);
    svcRow->setContentsMargins(10, 4, 10, 4);
    svcRow->setSpacing(6);
    struct SvcDef { const char *label; const char *obj; const char *cmd; };
    const SvcDef svcs[3] = {
        {"Fresh 15k/365d",  "carSvcFreshBtn",   "CAR_SVC 15000 365 30000 730"},
        {"Due Soon 500/14", "carSvcSoonBtn",    "CAR_SVC 500 14 500 14"},
        {"Overdue",         "carSvcOverdueBtn", "CAR_SVC 0 0 0 0"},
    };
    for (const auto &s : svcs) {
        auto *b = new QPushButton(s.label, svcBox);
        b->setObjectName(s.obj);
        const QString cmd = QString::fromLatin1(s.cmd);
        connect(b, &QPushButton::clicked, this, [this, cmd]() { emit commandRequested(cmd); });
        svcRow->addWidget(b);
    }
    rightCol->addWidget(svcBox);

    /* 4. Climatronic & Heaters (LSG 0x01 / 0x02) */
    auto *climBox = new QGroupBox("Climatronic & Heaters (LSG 0x01/0x02)", this);
    auto *climGrid = new QGridLayout(climBox);
    climGrid->setContentsMargins(10, 4, 10, 4);
    climGrid->setVerticalSpacing(4);
    climGrid->setHorizontalSpacing(8);

    climGrid->addWidget(new QLabel("Driver", climBox), 0, 0);
    m_climFlSlider = new QSlider(Qt::Horizontal, climBox);
    m_climFlSlider->setObjectName("carClimFlSlider");
    m_climFlSlider->setRange(32, 59);
    m_climFlSlider->setValue(43);
    m_climFlVal = new QLabel("21.5 °C", climBox);
    m_climFlVal->setMinimumWidth(52);
    m_climFlVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    connect(m_climFlSlider, &QSlider::valueChanged, this, [this](int v) {
        updateTempLabel(m_climFlVal, v);
        emitClimate();
    });
    climGrid->addWidget(m_climFlSlider, 0, 1);
    climGrid->addWidget(m_climFlVal, 0, 2);

    climGrid->addWidget(new QLabel("Pass.", climBox), 0, 3);
    m_climFrSlider = new QSlider(Qt::Horizontal, climBox);
    m_climFrSlider->setObjectName("carClimFrSlider");
    m_climFrSlider->setRange(32, 59);
    m_climFrSlider->setValue(43);
    m_climFrVal = new QLabel("21.5 °C", climBox);
    m_climFrVal->setMinimumWidth(52);
    m_climFrVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    connect(m_climFrSlider, &QSlider::valueChanged, this, [this](int v) {
        updateTempLabel(m_climFrVal, v);
        emitClimate();
    });
    climGrid->addWidget(m_climFrSlider, 0, 4);
    climGrid->addWidget(m_climFrVal, 0, 5);

    climGrid->addWidget(new QLabel("Fan", climBox), 1, 0);
    m_climFanSlider = new QSlider(Qt::Horizontal, climBox);
    m_climFanSlider->setObjectName("carClimFanSlider");
    m_climFanSlider->setRange(0, 7);
    m_climFanSlider->setValue(3);
    m_climFanVal = new QLabel("3", climBox);
    m_climFanVal->setMinimumWidth(20);
    m_climFanVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    connect(m_climFanSlider, &QSlider::valueChanged, this, [this](int v) {
        m_climFanVal->setText(QString::number(v));
        emitClimate();
    });
    climGrid->addWidget(m_climFanSlider, 1, 1);
    climGrid->addWidget(m_climFanVal, 1, 2);

    auto *seatRow = new QHBoxLayout();
    seatRow->setSpacing(4);
    seatRow->addWidget(new QLabel("Seat L", climBox));
    m_seatLCombo = new QComboBox(climBox);
    m_seatLCombo->setObjectName("carSeatLCombo");
    m_seatLCombo->addItems({"Off", "1", "2", "3"});
    connect(m_seatLCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { emitClimate(); });
    seatRow->addWidget(m_seatLCombo);
    seatRow->addWidget(new QLabel("R", climBox));
    m_seatRCombo = new QComboBox(climBox);
    m_seatRCombo->setObjectName("carSeatRCombo");
    m_seatRCombo->addItems({"Off", "1", "2", "3"});
    connect(m_seatRCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { emitClimate(); });
    seatRow->addWidget(m_seatRCombo);
    climGrid->addLayout(seatRow, 1, 3, 1, 3);

    auto *flagRow = new QHBoxLayout();
    flagRow->setSpacing(4);
    auto makeToggle = [&](const char *label, const char *obj, bool initOn) {
        auto *b = new QPushButton(label, climBox);
        b->setObjectName(obj);
        b->setCheckable(true);
        b->setChecked(initOn);
        connect(b, &QPushButton::toggled, this, [this](bool) { emitClimate(); });
        flagRow->addWidget(b);
        return b;
    };
    m_climAutoBtn = makeToggle("AUTO",     "carClimAutoBtn", true);
    m_climAcBtn   = makeToggle("A/C",      "carClimAcBtn",   true);
    m_climSyncBtn = makeToggle("SYNC",     "carClimSyncBtn", false);
    m_climAuxBtn  = makeToggle("Aux Heat", "carClimAuxBtn",  false);
    climGrid->addLayout(flagRow, 2, 0, 1, 6);
    rightCol->addWidget(climBox);

    /* 5. Driving Profile (FPA / LSG 0x17) */
    auto *fpaBox = new QGroupBox("Driving Profile (FPA / LSG 0x17)", this);
    auto *fpaVbox = new QVBoxLayout(fpaBox);
    fpaVbox->setContentsMargins(10, 4, 10, 4);
    fpaVbox->setSpacing(4);
    auto *fpaRow = new QHBoxLayout();
    fpaRow->setSpacing(4);
    /* VW FPA profile IDs verified in 5532 HMI 0x29b514:
     * 1=Comfort, 2=Normal, 3=Sport, 4=Offroad, 5=Eco, 6=Race, 7=Individual */
    struct FpaDef { const char *label; const char *obj; int mode; };
    const FpaDef fpas[5] = {
        {"Eco",     "carFpaEcoBtn",     5},
        {"Normal",  "carFpaNormalBtn",  2},
        {"Sport",   "carFpaSportBtn",   3},
        {"Comfort", "carFpaComfortBtn", 1},
        {"Indiv",   "carFpaIndivBtn",   7},
    };
    for (int i = 0; i < 5; ++i) {
        auto *b = new QPushButton(fpas[i].label, fpaBox);
        b->setObjectName(fpas[i].obj);
        b->setCheckable(true);
        const int mode = fpas[i].mode;
        m_fpaBtns[i] = {b, mode};
        connect(b, &QPushButton::clicked, this, [this, mode]() {
            setFpaVisual(mode);
            emit commandRequested(QString("CAR_FPA %1").arg(mode));
        });
        fpaRow->addWidget(b);
    }
    setFpaVisual(2);
    fpaVbox->addLayout(fpaRow);

    auto *hint = new QLabel("Car Settings submenus are interactive directly on the touchscreen.", fpaBox);
    hint->setStyleSheet("color: #8ea2bc; font-size: 10px;");
    fpaVbox->addWidget(hint);
    rightCol->addWidget(fpaBox);
    rightCol->addStretch(1);

    root->addLayout(leftCol, 1);
    root->addLayout(rightCol, 1);
}

void MqbCarTab::updateTempLabel(QLabel *lbl, int c2) {
    lbl->setText(QString("%1.%2 °C").arg(c2 / 2).arg((c2 % 2) ? 5 : 0));
}

void MqbCarTab::emitClimate() {
    const int flags = (m_climAutoBtn->isChecked() ? 1 : 0) |
                      (m_climAcBtn->isChecked() ? 2 : 0) |
                      (m_climSyncBtn->isChecked() ? 4 : 0) |
                      (m_climAuxBtn->isChecked() ? 8 : 0);
    emit commandRequested(QString("CAR_CLIM %1 %2 %3 %4 %5 %6")
                              .arg(m_climFlSlider->value())
                              .arg(m_climFrSlider->value())
                              .arg(m_climFanSlider->value())
                              .arg(flags)
                              .arg(m_seatLCombo->currentIndex())
                              .arg(m_seatRCombo->currentIndex()));
}

void MqbCarTab::setFpaVisual(int mode) {
    for (const auto &entry : m_fpaBtns) {
        if (!entry.btn) continue;
        QSignalBlocker blk(entry.btn);
        entry.btn->setChecked(entry.mode == mode);
    }
}

void MqbCarTab::resetForReboot() {
    {
        QSignalBlocker b1(m_rangeSlider);
        m_rangeSlider->setValue(520);
        m_rangeVal->setText("520 km");
    }
    {
        QSignalBlocker b2(m_consSlider);
        m_consSlider->setValue(64);
        m_consVal->setText("6.4 L/100");
    }
    {
        QSignalBlocker b3(m_tripBankCombo), b4(m_tripDistSpin), b5(m_tripTimeSpin), b6(m_tripSpdSpin);
        m_tripBankCombo->setCurrentIndex(0);
        m_tripDistSpin->setValue(42);
        m_tripTimeSpin->setValue(48);
        m_tripSpdSpin->setValue(53);
    }
    {
        QSignalBlocker b7(m_liveDriveBtn);
        m_liveDriveBtn->setChecked(false);
        m_liveDriveBtn->setText("Live Drive Sim: OFF");
    }
    {
        QSignalBlocker b8(m_ssCombo);
        m_ssCombo->setCurrentIndex(0);
    }
    {
        QSignalBlocker b10(m_climFlSlider), b11(m_climFrSlider), b12(m_climFanSlider);
        QSignalBlocker b13(m_climAutoBtn), b14(m_climAcBtn), b15(m_climSyncBtn), b16(m_climAuxBtn);
        QSignalBlocker b17(m_seatLCombo), b18(m_seatRCombo);
        m_climFlSlider->setValue(43);
        updateTempLabel(m_climFlVal, 43);
        m_climFrSlider->setValue(43);
        updateTempLabel(m_climFrVal, 43);
        m_climFanSlider->setValue(3);
        m_climFanVal->setText("3");
        m_climAutoBtn->setChecked(true);
        m_climAcBtn->setChecked(true);
        m_climSyncBtn->setChecked(false);
        m_climAuxBtn->setChecked(false);
        m_seatLCombo->setCurrentIndex(0);
        m_seatRCombo->setCurrentIndex(0);
    }
    setFpaVisual(2);
}
