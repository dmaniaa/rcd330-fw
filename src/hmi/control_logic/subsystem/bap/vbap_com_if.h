#ifndef RCD330_HMI_VBAP_COM_IF_H
#define RCD330_HMI_VBAP_COM_IF_H

#include <stdint.h>

// Stock 0x001fd628 expands the low four bits into separate diagnostic fields.
struct CarAdaptation {
    uint8_t flags[48];
};

struct CarStatus {
    struct Feature {
        uint8_t status, detail;
    } fsg[0x91];
    struct Service {
        uint8_t status, unit;
        uint32_t value; // Distance in whole units or days, alternating from 1B.
    } service[4];
    struct Trip {
        bool received;
        uint16_t consumption, secondary;
        uint8_t unit, format;
        uint32_t distance, minutes;
        uint16_t speed;
        uint8_t distanceUnit, speedUnit;
    } trip[3];
    uint16_t range, secondaryRange;
    uint8_t rangeUnit, rangeStatus;
    int16_t temperature; // Tenths, signed on MQB.
    uint8_t temperatureUnit;
    bool temperatureValid;
    uint8_t sensor1, sensor2;
    bool sensor2Enabled;
    uint8_t drivingProfile;   // +0x51c, selector 0x49
    uint8_t climatronicMode;  // +0x670, selector 0x5b
    bool tripEnabled[3];      // +0x548..+0x54a (fsg 0x19, 0x18, 0x17 != 0)
    bool persActive;          // +0x970, 0xa2:0x09 sub 5
    uint8_t heaterSteer;      // +0x6b
    uint8_t heaterWindow;     // +0x67
    uint8_t heaterPark;       // +0x68
    uint8_t mfaFlags[11];     // +0x265..+0x26f (0..8 from 0x45, 9=eco/0x269, 10=conv/0x268 from 0x46)
    bool mfaCfg[11];          // +0x52b..+0x535 (0..8 from 0x5e, 9..10 from 0x5f)
    char vin[18];             // +0x270 (17 chars + NUL from 0xa2:0x07)
    uint8_t ssState;          // +0x5e (selector 0x9d)
    uint16_t ssReasonCount;   // +0x18 (selector 0xa2)
    uint8_t ssReasons[32];    // +0x1c.. (selector 0xa2 op 1)
    uint8_t ssRestartCount;   // +0x5d (selector 0xa3)
    uint8_t ssRestartReason;  // +0x5c (selector 0xa3 op 1)
    uint16_t ssProhibitCount; // +0x3c (selector 0xa4)
    uint8_t ssProhibitReasons[32]; // +0x40.. (selector 0xa4 op 1)
    bool drivingLock;         // +0x69 (selector 0x4a)
    // ESC (selectors 0x10, 0x25, 0xb8)
    uint8_t escStatus;        // +0x23b
    uint8_t escTcType;        // +0x296
    bool escValid[5];         // +0x75,+0x74,+0x73,+0x72,+0x76 -> dropdown items 0..4
    // Mirrors & Wipers (selectors 0x2c, 0x2d, 0x2e, 0x6e)
    uint8_t mirrorSync;       // +0x260
    uint8_t mirrorLower;      // +0x261
    uint8_t mirrorFold;       // +0x262
    uint8_t autoWiper;        // +0x263
    uint8_t rearWiper;        // +0x264
    bool mirrorCfg[3];        // [0]=lower(+0x292), [1]=fold(+0x293), [2]=sync(+0x294)
    // Seats (selectors 0x9c, 0x89, 0xb9)
    uint8_t seatKeyActive;    // +0x257 (599)
    uint8_t seatEasyLeft;     // +0x258 (600)
    uint8_t seatEasyRight;    // +0x259
    bool seatEasyCfg[2];      // +0x610, +0x611
    // Opening & Closing (selectors 0x1f..0x24, 0x77..0x79, 0xa8, 0xac)
    uint8_t winAutoClose;     // +0x251
    uint8_t winRainClose;     // +0x252
    uint8_t easyOpen;         // +0x253
    uint8_t winComfort;       // +0x255
    uint8_t bootCover;        // +0x256
    uint8_t doorUnlockZone;   // +0x25a
    uint8_t doorUnlockMode;   // +0x25b
    uint8_t autoLock;         // +0x25c
    uint8_t autoUnlock;       // +0x25d
    uint8_t alarmSystem;      // +0x25e
    uint8_t intMonitor;       // +0x25f
    bool doorUnlockValid[3];  // +0x96d..+0x96f
    // Personalization (selectors 0x99, 0xa9, 0xaa, 0xab, 0xb7)
    struct PersUser {
        uint8_t type;
        uint8_t len;
        char name[68];
    } persUsers[4];           // +0xb0..+0x1cf
    uint8_t persSystemActive; // +0x70 (selector 0xaa [1])
    uint8_t persKeyAssign;    // +0x71 (selector 0xaa [2])
    uint8_t persActiveUser;   // +0xa4 (selector 0xa9 [1])
    uint8_t persStatus;       // +0xab (selector 0xab [1])
    bool persCfg[3];          // +0xa8..+0xaa (selector 0xb7 [1..3])
    // Light (selectors 0x11..0x14, 0x74, 0x8e..0x98)
    uint8_t lightPanel;       // +0x228 (0x11)
    uint8_t lightDoor;        // +0x229 (0x13)
    uint8_t lightCockpit;     // +0x22a (0x12)
    uint8_t lightFoot;        // +0x22b (0x14)
    uint8_t lightRoof;        // +0x22c (0x74)
    uint8_t lightHeadlight;   // +0x22d (0x96)
    uint8_t lightComing;      // +0x22e (0x97)
    uint8_t lightLeaving;     // +0x22f (0x98)
    uint8_t lightSwitchTime;  // +0x77 (0x91)
    uint8_t lightTravelMode;  // +0x78 (0x95)
    uint8_t lightDynAssist;   // +0x79 (0x8e)
    uint8_t lightAssist;      // +0x7a (0x8f)
    uint8_t lightAfs;         // +0x7b (0x90)
    uint8_t lightRain;        // +0x7c (0x92)
    uint8_t lightDaytime;     // +0x7d (0x93)
    uint8_t lightMotorway;    // +0x7e (0x94)
    // Driver Assistance (selectors 0x7b..0x8d, 0x9a, 0x9b)
    uint8_t daAccDist;        // +0x80 (0x7b)
    uint8_t daAccLastDist;    // +0x84 (0x7c)
    uint8_t daAccProgram;     // +0x88 (0x7d)
    uint8_t daFrontActive;    // +0x8c (0x7e)
    uint8_t daFrontAdvWarn;   // +0x8d (0x7f)
    uint8_t daFrontPrewarn;   // +0x90 (0x80)
    uint8_t daFrontDistWarn;  // +0x94 (0x81)
    uint8_t daFrontCity;      // +0x95 (0x9a)
    uint8_t daSideActive;     // +0x96 (0x82)
    uint8_t daSideBright;     // +0x98 (0x83)
    uint8_t daBlindActive;    // +0x9c (0x9b)
    uint8_t daBlindSound;     // +0x9d (0x84)
    uint8_t daLaneActive;     // +0x9e (0x85)
    uint8_t daLaneGuidance;   // +0x9f (0x86)
    uint8_t daLaneWarnStr;    // +0x218 (0x87)
    uint8_t daFatigue;        // +0x21c (0x88)
    uint8_t daPreCrash;       // +0x21e (0x8a)
    uint8_t daRoadSign;       // +0x21f (0x8b)
    uint8_t daPedActive;      // +0x220 (0x8c)
    uint8_t daPedTiming;      // +0x224 (0x8d)
    // Individual Profile (FPA array selector 0x7a)
    struct FpaItem {
        uint8_t funcId;
        uint32_t validMask;
        uint8_t curValue;
    } fpaItems[32];
    uint16_t fpaLength;       // +0x944
    uint16_t fpaStart;        // +0x948
    uint16_t fpaCount;        // +0x94c
    // Climate (stock VBAPProxy +0x614..+0x69f, +0x6b..+0x6f, +0x281, +0x5f1..+0x5f3)
    struct ClimTimer {
        uint8_t minute;
        uint8_t hour;
        uint8_t weekday;      // 1..7 Mon..Sun, 8 = daily/every day
        uint8_t day;
        uint8_t month;
        uint8_t yearHi;
        uint8_t yearLo;
        uint8_t pad;
    } climTimers[3];          // +0x64a..+0x661 (selectors 0x33..0x35)
    uint8_t climMaster;       // +0x614 (selector 0x5c, init 1)
    uint8_t climWinHeater;    // +0x615 (selector 0x3f)
    uint8_t climSwHeater[4];  // +0x616..+0x619 (selectors 0x2b/0x40: active, auto, level, syncSeat)
    uint8_t climProfile;      // +0x61a (selector 0x27)
    uint8_t climAutoRecirc;   // +0x61b (selector 0x28)
    uint8_t climAutoAuxHeater;// +0x61c (selector 0x29)
    uint8_t climAutoWinHeater;// +0x61d (selector 0x2a)
    uint8_t climSwSyncSeat;   // +0x61e (selector 0x2b/0x40 data[4])
    uint8_t climTempLeft[3];  // +0x61f..+0x621 (selector 0x3b: hi, lo, unit)
    uint8_t climTempRight[3]; // +0x622..+0x624 (selector 0x3c: hi, lo, unit)
    uint8_t climTempRear[3];  // +0x625..+0x627 (selector 0x9f: hi, lo, unit)
    uint8_t climSync;         // +0x628 (selector 0x9e)
    uint8_t climRearLock;     // +0x62d (selector 0xa5)
    uint8_t climZoneLeft[5];  // +0x62e..+0x632 (selector 0x3d: auto, up, mid, down, blower)
    uint8_t climZoneRight[5]; // +0x633..+0x637 (selector 0x3e: auto, up, mid, down, blower)
    uint8_t climLastCmd[5];   // +0x638..+0x63c (last 0x4a command sent)
    bool climPopupShown;      // +0x63d
    uint8_t climSeatPopup[4]; // +0x63e..+0x641 (FL, RL, FR, RR seat heater popup flags)
    uint8_t climParkTimerSel; // +0x662 (selector 0x32)
    uint8_t climParkRemain;   // +0x663 (selector 0x6a)
    uint8_t climParkMode;     // +0x664 (selector 0x2f)
    uint8_t climParkActive;   // +0x665 (selector 0x30)
    uint8_t climParkStatus[4];// +0x666..+0x669 (selector 0x31)
    uint8_t climParkDuration; // +0x66a (selector 0x4e data[1], init 30)
    uint8_t climParkDurStep;  // +0x66b (selector 0x4e data[2])
    uint8_t climSeatRR;       // +0x66c (selector 0x52)
    uint8_t climSeatFR;       // +0x66d (selector 0x50)
    uint8_t climSeatFL;       // +0x66e (selector 0x4f)
    uint8_t climSeatRL;       // +0x66f (selector 0x51)
    uint8_t climSwHeaterAuto; // +0x6d (selector 0x2b/0x40 data[2] != 0)
    uint8_t climSwHeaterLevel;// +0x281 (selector 0x2b/0x40 data[3], init 1)
    uint8_t climSwHeaterSync; // +0x6c (selector 0x2b/0x40 data[4] != 0)
    uint8_t climPureAirActive;// +0x6e (selector 0x76 data[1])
    bool climPureAirProgress; // +0x6f (selector 0x76 data[2] != 0)
    bool climCfgFlags[3];     // +0x5f1..+0x5f3 (selector 0x61 data[1], data[2], data[4])
    uint32_t climFuncMaster;  // +0x674 (fsg 0x30)
    uint32_t climFuncPureAir; // +0x678 (fsg 0x79)
    uint32_t climFuncSync;    // +0x67c (fsg 0x80)
    uint32_t climFuncRearLock;// +0x680 (fsg 0x7a)
    uint32_t climFuncRearTemp;// +0x684 (fsg 0x51)
    uint32_t climFuncSetup;   // +0x688 (fsg 0x02..0x0a + adaptation 9)
    uint32_t climFuncWinHeater;// +0x68c (fsg 0x3c)
    uint32_t climFuncSwHeater;// +0x690 (fsg 0x3a + climCfgFlags[0])
    bool climSeatFunc[4];     // +0x694..+0x697 (FL 0x39, RL 0x38, FR 0x37, RR 0x36)
    uint32_t climDisplayMode; // +0x69c (1..4)
    uint16_t vehicleSpeed;    // +0x284 (0xa2:0x00)
    bool speedDrivingLock;    // +0x536 (0xa2:0x00 vs diag speed limit)
    bool fpaPopupShown;       // +0x60c (selector 0x4d sub 2)
    uint32_t fpaPopupId;      // +0x520 (selector 0x4d sub 1)
    bool fpaProfiles[7];      // +0x524..+0x52a (selector 0x60: comfort, normal, sport, eco, race, offroad, individual)
    uint8_t tpmsCalcResult;   // +0x538 (selector 0x44)
    // OPS / PDC (Task 8: stock VBAPProxy +0x62..+0x6a, +0x247..+0x24a, +0x254, +0x297..+0x2ba, +0x59a..+0x608, +0x96c)
    bool opsMute;             // +0x62 (selector 0x00)
    bool opsManeuver;         // +0x63 (selector 0xa7)
    bool pdcSetupManeuver;    // +0x64 (selector 0xa6)
    bool opsTrailer;          // +0x6a (selector 0x09)
    bool pdcAutoActivate;     // +0x254 (selector 0xa0)
    uint8_t pdcFrontVol;      // +0x247 (selector 0x42 [2], init 1)
    uint8_t pdcFrontFreq;     // +0x248 (selector 0x42 [1], init 1)
    uint8_t pdcRearVol;       // +0x249 (selector 0x43 [2], init 1)
    uint8_t pdcRearFreq;      // +0x24a (selector 0x43 [1], init 1)
    // Distances +0x297..+0x2a6: [0..3]=vra,vrm,vlm,vla; [4..7]=hra,hrm,hlm,hla; [8..11]=rsv..rsh; [12..15]=lsv..lsh
    uint8_t opsDist[16];
    // Sensor counts +0x2a7..+0x2aa: [0]=front, [1]=rear, [2]=right, [3]=left
    uint8_t opsSensorCount[4];
    // Sensor status +0x2ab..+0x2ba (same index order as opsDist)
    uint8_t opsStat[16];
    uint8_t opsPopupMode;     // +0x59a (0=none, 1/2=OPS, 3/4=RVC, 5=toggle)
    bool opsPopupActive;      // +0x608 (ack mode != 0)
    bool opsRvcFlag;          // +0x96c (mode 3 ack data[3] != 0)
    uint8_t carInfoFlag59c;   // +0x59c (0xa2:0x06 data[5])
    uint8_t carInfoFlag59d;   // +0x59d (0xa2:0x06 data[6])
};

#endif
