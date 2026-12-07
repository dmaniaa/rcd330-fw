#include <QtTest/QtTest>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFocusEvent>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QSignalSpy>
#include <QStatusBar>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtEndian>
#include <sys/wait.h>
#include <unistd.h>
#include "bezel_button.h"
#include "coding_bridge.h"
#include "main_window.h"
#include "mqb_car_tab.h"
#include "rfb_protocol.h"
#include "rfb_widget.h"
#include "rotary_knob_widget.h"
#include "vehicle_tab.h"
#include "vip_client.h"

static void appendU16BE(QByteArray &buf, quint16 v) {
    char b[2];
    qToBigEndian(v, b);
    buf.append(b, 2);
}

static void appendU32BE(QByteArray &buf, quint32 v) {
    char b[4];
    qToBigEndian(v, b);
    buf.append(b, 4);
}

static void appendS32BE(QByteArray &buf, qint32 v) {
    appendU32BE(buf, static_cast<quint32>(v));
}

class TestRcd330Gui : public QObject {
    Q_OBJECT

private slots:
    void testRfbHandshakeFragmentedRawAndCopyRect() {
        RfbSession s;
        QByteArray out;
        bool dirty = false;
        QString err;

        QVERIFY(s.feed("RFB 003.008\n", out, dirty, err));
        QCOMPARE(out, QByteArray("RFB 003.008\n"));
        QCOMPARE(s.state(), RfbSession::State::AwaitingSecurityTypes);

        out.clear();
        QByteArray secTypes;
        secTypes.append(char(1));
        secTypes.append(char(1));
        QVERIFY(s.feed(secTypes, out, dirty, err));
        QCOMPARE(out, QByteArray(1, char(1)));
        QCOMPARE(s.state(), RfbSession::State::AwaitingSecurityResult);

        out.clear();
        QVERIFY(s.feed(QByteArray(4, '\0'), out, dirty, err));
        QCOMPARE(out, QByteArray(1, char(1)));
        QCOMPARE(s.state(), RfbSession::State::AwaitingServerInit);

        QByteArray init;
        appendU16BE(init, 8);
        appendU16BE(init, 4);
        init.append(QByteArray(16, '\0'));
        appendU32BE(init, 4);
        init.append("QEMU");
        out.clear();
        QVERIFY(s.feed(init, out, dirty, err));
        QCOMPARE(s.state(), RfbSession::State::Ready);
        QCOMPARE(s.framebuffer().size(), QSize(8, 4));
        QCOMPARE(out.size(), 46);
        QCOMPARE(quint8(out[0]), quint8(0));
        QCOMPARE(quint8(out[20]), quint8(2));
        QCOMPARE(quint8(out[36]), quint8(3));

        QByteArray fbu;
        fbu.append(char(0));
        fbu.append(char(0));
        appendU16BE(fbu, 2);
        appendU16BE(fbu, 0); appendU16BE(fbu, 0);
        appendU16BE(fbu, 2); appendU16BE(fbu, 2);
        appendS32BE(fbu, 0);
        const quint32 redLe = qToLittleEndian<quint32>(0x00FF0000u);
        for (int i = 0; i < 4; ++i) {
            fbu.append(reinterpret_cast<const char *>(&redLe), 4);
        }
        appendU16BE(fbu, 1); appendU16BE(fbu, 1);
        appendU16BE(fbu, 2); appendU16BE(fbu, 2);
        appendS32BE(fbu, 1);
        appendU16BE(fbu, 0); appendU16BE(fbu, 0);

        bool sawDirty = false;
        out.clear();
        for (int i = 0; i < fbu.size(); i += 3) {
            QByteArray chunkOut;
            QVERIFY2(s.feed(fbu.mid(i, 3), chunkOut, dirty, err), qPrintable(err));
            out.append(chunkOut);
            sawDirty = sawDirty || dirty;
        }
        QVERIFY(sawDirty);
        QCOMPARE(out.size(), 10);
        QCOMPARE(quint8(out[0]), quint8(3));
        QCOMPARE(quint8(out[1]), quint8(1));
        QCOMPARE(qRed(s.framebuffer().pixel(0, 0)), 255);
        QCOMPARE(qRed(s.framebuffer().pixel(2, 2)), 255);
        QCOMPARE(qRed(s.framebuffer().pixel(3, 3)), 0);

        QByteArray dsz;
        dsz.append(char(0)); dsz.append(char(0));
        appendU16BE(dsz, 1);
        appendU16BE(dsz, 0); appendU16BE(dsz, 0);
        appendU16BE(dsz, 800); appendU16BE(dsz, 480);
        appendS32BE(dsz, -223);
        out.clear();
        QVERIFY(s.feed(dsz, out, dirty, err));
        QCOMPARE(s.framebuffer().size(), QSize(800, 480));
    }

    void testRfbPointerCoordinateClamping() {
        RfbScreenWidget w;
        w.resize(800, 480);
        QCOMPARE(w.mapWidgetToFramebuffer(QPointF(0, 0)), QPoint(0, 0));
        QCOMPARE(w.mapWidgetToFramebuffer(QPointF(799, 479)), QPoint(799, 479));
        QCOMPARE(w.mapWidgetToFramebuffer(QPointF(-50, -10)), QPoint(0, 0));
        QCOMPARE(w.mapWidgetToFramebuffer(QPointF(1200, 900)), QPoint(799, 479));

        w.resize(400, 240);
        QCOMPARE(w.mapWidgetToFramebuffer(QPointF(200, 120)), QPoint(400, 240));

        QByteArray ev = RfbSession::buildPointerEvent(1, 320, 240);
        QCOMPARE(ev.size(), 6);
        QCOMPARE(quint8(ev[0]), quint8(5));
        QCOMPARE(quint8(ev[1]), quint8(1));
        QCOMPARE(qFromBigEndian<quint16>(reinterpret_cast<const uchar *>(ev.constData() + 2)), quint16(320));
        QCOMPARE(qFromBigEndian<quint16>(reinterpret_cast<const uchar *>(ev.constData() + 4)), quint16(240));
    }

    void testVipClientProtocolHardening() {
        QTcpServer srv;
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));

        VipClient cli;
        QVERIFY(!cli.sendCommand("TUNER 9850 TEST\nRAW 1 1 2 3"));
        QVERIFY(!cli.sendCommand("PING\rOK"));
        QVERIFY(!cli.sendCommand("   "));

        QTcpSocket *serverSide = nullptr;
        connect(&srv, &QTcpServer::newConnection, &srv, [&]() {
            serverSide = srv.nextPendingConnection();
        });

        QString pingReply;
        bool sawReboot = false;
        connect(&cli, &VipClient::rebootObserved, &cli, [&]() { sawReboot = true; });
        QVERIFY(cli.sendCommand("PING", [&](const QString &r) { pingReply = r; }));

        cli.connectToServer("127.0.0.1", srv.serverPort());
        QTRY_VERIFY_WITH_TIMEOUT(serverSide != nullptr, 2000);

        QTRY_VERIFY_WITH_TIMEOUT(serverSide->bytesAvailable() >= 5, 2000);
        QCOMPARE(serverSide->readAll(), QByteArray("PING\n"));

        serverSide->write("HOST_TX 0x05 0x01 len=3\nREBOOT POWER_10S\nPONG rcd");
        serverSide->flush();
        QTest::qWait(30);
        QVERIFY(pingReply.isEmpty());
        QVERIFY(sawReboot);

        serverSide->write("330-vip\n");
        serverSide->flush();
        QTRY_COMPARE_WITH_TIMEOUT(pingReply, QString("PONG rcd330-vip"), 2000);
        QVERIFY(cli.isConnected());
    }

    void testCodingBridgeRoundTrip() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString script = QDir(QStringLiteral(RCD330_REPO_ROOT)).filePath("tools/rcd330_coding.py");
        const QString codingFile = dir.filePath("coding.json");

        CodingBridge bridge(script, codingFile, "5624_VW");
        CodingPayload p;
        QString err;
        QVERIFY2(bridge.load(p, err), qPrintable(err));
        QCOMPARE(p.platform, QString("PQ"));
        QVERIFY(p.rvcEnabled);
        QVERIFY(p.pqVehicles.contains(19));

        QJsonObject upd;
        upd["rvc_enabled"] = false;
        upd["ops_mode"] = "360";
        upd["eng_mode"] = true;
        QVERIFY2(bridge.apply(upd, true, p, err), qPrintable(err));
        QVERIFY(!p.rvcEnabled);
        QCOMPARE(p.opsMode, QString("360"));
        QVERIFY(p.engMode);
        QVERIFY(QFileInfo::exists(codingFile));

        QVERIFY2(bridge.reset(true, p, err), qPrintable(err));
        QVERIFY(p.rvcEnabled);
        QCOMPARE(p.opsMode, QString("8K"));
        QVERIFY(!p.engMode);
    }

    void testBezelButtonLongPressAndSafetyGuards() {
        BezelButton btn("SETUP", "SETUP", BezelButton::HoldMode::StandardHardkey);
        btn.show();
        QStringList events;
        connect(&btn, &BezelButton::keyPressed, &btn, [&](const QString &k) { events << ("DOWN:" + k); });
        connect(&btn, &BezelButton::keyReleased, &btn, [&](const QString &k) { events << ("UP:" + k); });

        QTest::mousePress(&btn, Qt::LeftButton);
        QVERIFY(btn.isHeld());
        QCOMPARE(events, QStringList({"DOWN:SETUP"}));
        QTest::mouseRelease(&btn, Qt::LeftButton);
        QVERIFY(!btn.isHeld());
        QCOMPARE(events, QStringList({"DOWN:SETUP", "UP:SETUP"}));

        events.clear();
        btn.startScriptedHold(80);
        QVERIFY(btn.isHeld());
        QCOMPARE(events, QStringList({"DOWN:SETUP"}));
        QTRY_VERIFY_WITH_TIMEOUT(!btn.isHeld(), 1000);
        QCOMPARE(events, QStringList({"DOWN:SETUP", "UP:SETUP"}));

        events.clear();
        btn.startScriptedHold(5000);
        QCOMPARE(events, QStringList({"DOWN:SETUP"}));
        QTest::mousePress(&btn, Qt::LeftButton);
        QVERIFY(!btn.isHeld());
        QCOMPARE(events, QStringList({"DOWN:SETUP", "UP:SETUP"}));
        QTest::mouseRelease(&btn, Qt::LeftButton);
        QCOMPARE(events, QStringList({"DOWN:SETUP", "UP:SETUP"}));

        events.clear();
        QTest::mousePress(&btn, Qt::LeftButton);
        QVERIFY(btn.isHeld());
        btn.hide();
        QVERIFY(!btn.isHeld());
        QCOMPARE(events, QStringList({"DOWN:SETUP", "UP:SETUP"}));

        // Safety guard: focusOut releases active manual hold
        btn.show();
        events.clear();
        QTest::mousePress(&btn, Qt::LeftButton);
        QVERIFY(btn.isHeld());
        QFocusEvent focusOut(QEvent::FocusOut);
        QCoreApplication::sendEvent(&btn, &focusOut);
        QVERIFY(!btn.isHeld());
        QCOMPARE(events, QStringList({"DOWN:SETUP", "UP:SETUP"}));
    }

    void testMainWindowDockToggleAndCodingPlatformSwitch() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        GuiConfig cfg;
        cfg.fwName = "5624_VW";
        cfg.codingFile = dir.filePath("mw_coding.json");
        cfg.codingScript = QDir(QStringLiteral(RCD330_REPO_ROOT)).filePath("tools/rcd330_coding.py");
        cfg.autoConnect = false;

        MainWindow win(cfg);
        win.show();
        QVERIFY(win.isDockVisible());
        win.toggleDock();
        QVERIFY(!win.isDockVisible());
        win.toggleDock();
        QVERIFY(win.isDockVisible());

        QVERIFY(win.codingTab() != nullptr);
        QCOMPARE(win.codingTab()->currentPlatform(), QString("PQ"));
        QVERIFY(win.codingTab()->isPqVehicleRowVisible());
        QVERIFY(!win.codingTab()->isMqbVehicleRowVisible());

        // Apply Raw Hex with 2-speaker PQ coding (B2=0x02) must NOT be overwritten by stale 4-speaker dropdown
        auto *hexInput = win.codingTab()->findChild<QLineEdit *>("hexInput");
        auto *spkBox = win.codingTab()->findChild<QComboBox *>("speakersCombo");
        auto *applyRawBtn = win.codingTab()->findChild<QPushButton *>("applyRawHexBtn");
        QVERIFY(hexInput != nullptr);
        QVERIFY(spkBox != nullptr);
        QVERIFY(applyRawBtn != nullptr);
        QCOMPARE(spkBox->currentData().toInt(), 4);
        hexInput->setText("0E000240020013");
        applyRawBtn->click();
        QCOMPARE(hexInput->text().trimmed().toUpper(), QString("0E000240020013"));
        QCOMPARE(spkBox->currentData().toInt(), 2);
        QVERIFY2(win.codingTab()->statusMessage().contains("VIP offline"),
                 qPrintable(win.codingTab()->statusMessage()));

        auto *platBox = win.codingTab()->findChild<QComboBox *>("platformCombo");
        QVERIFY(platBox != nullptr);
        const int mqbIdx = platBox->findData("MQB");
        QVERIFY(mqbIdx >= 0);
        platBox->setCurrentIndex(mqbIdx);
        QCOMPARE(win.codingTab()->currentPlatform(), QString("MQB"));
        QVERIFY(!win.codingTab()->isPqVehicleRowVisible());
        QVERIFY(win.codingTab()->isMqbVehicleRowVisible());
    }

    void testMainWindowDetectsExitedQemuZombie() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // Fork a child that exits immediately and remains an unreaped zombie (simulating bash background QEMU)
        const pid_t child = ::fork();
        QVERIFY(child >= 0);
        if (child == 0) {
            ::_exit(0);
        }
        // Wait briefly so child enters Z state
        QTest::qWait(80);

        GuiConfig cfg;
        cfg.fwName = "5624_VW";
        cfg.codingFile = dir.filePath("z_coding.json");
        cfg.codingScript = QDir(QStringLiteral(RCD330_REPO_ROOT)).filePath("tools/rcd330_coding.py");
        cfg.autoConnect = false;
        cfg.qemuPid = static_cast<qint64>(child);

        MainWindow win(cfg);
        auto *badge = win.findChild<QLabel *>("statusBadge");
        QVERIFY(badge != nullptr);
        // Must detect zombie PID and mark QEMU exited within 2s
        QTRY_COMPARE_WITH_TIMEOUT(badge->text(), QString("QEMU process exited"), 2500);

        int status = 0;
        ::waitpid(child, &status, 0);
    }

    void testVehicleTabCl58LightSensorAndBatteryControls() {
        VehicleTab tab;
        QStringList cmds;
        connect(&tab, &VehicleTab::commandRequested, &tab, [&](const QString &c) { cmds << c; });

        // Bogus Fuel Level slider removed; CL_58, Light Sensor, and Battery controls present
        QVERIFY(tab.findChild<QSlider *>("fuelSlider") == nullptr);
        auto *cl58Off = tab.findChild<QPushButton *>("cl58OffBtn");
        auto *cl58On = tab.findChild<QPushButton *>("cl58OnBtn");
        auto *cl58Sl = tab.findChild<QSlider *>("cl58Slider");
        auto *lightSl = tab.findChild<QSlider *>("lightSlider");
        auto *battSl = tab.findChild<QSlider *>("battSlider");
        auto *battLowBtn = tab.findChild<QPushButton *>("battLowBtn");
        auto *battCritBtn = tab.findChild<QPushButton *>("battCritBtn");
        auto *battOkBtn = tab.findChild<QPushButton *>("battOkBtn");
        QVERIFY(cl58Off != nullptr);
        QVERIFY(cl58On != nullptr);
        QVERIFY(cl58Sl != nullptr);
        QVERIFY(lightSl != nullptr);
        QVERIFY(battSl != nullptr);
        QVERIFY(battLowBtn != nullptr);
        QVERIFY(battCritBtn != nullptr);
        QVERIFY(battOkBtn != nullptr);

        QCOMPARE(cl58Sl->value(), 0);
        QCOMPARE(lightSl->value(), 128);
        QCOMPARE(battSl->value(), 126);

        cl58On->click();
        QCOMPARE(cl58Sl->value(), 100);
        QVERIFY(cl58On->isChecked());
        QCOMPARE(cmds.last(), QString("CL58 100"));

        cl58Sl->setValue(60);
        QCOMPARE(cmds.last(), QString("CL58 60"));

        cl58Off->click();
        QCOMPARE(cl58Sl->value(), 0);
        QVERIFY(cl58Off->isChecked());
        QCOMPARE(cmds.last(), QString("CL58 0"));

        lightSl->setValue(220);
        QCOMPARE(cmds.last(), QString("LIGHT 220"));

        battLowBtn->click();
        QCOMPARE(battSl->value(), 112);
        QCOMPARE(cmds.last(), QString("BATT 112"));

        battCritBtn->click();
        QCOMPARE(battSl->value(), 102);
        QCOMPARE(cmds.last(), QString("BATT 102"));

        battOkBtn->click();
        QCOMPARE(battSl->value(), 126);
        QCOMPARE(cmds.last(), QString("BATT 126"));

        // resetForReboot restores defaults silently without emitting commands
        cl58Sl->setValue(80);
        lightSl->setValue(30);
        battSl->setValue(105);
        cmds.clear();
        tab.resetForReboot();
        QCOMPARE(cl58Sl->value(), 0);
        QVERIFY(cl58Off->isChecked());
        QCOMPARE(lightSl->value(), 128);
        QCOMPARE(battSl->value(), 126);
        QVERIFY(cmds.isEmpty());
    }

    void testHandbrakeAndCanLanguageControls() {
        VehicleTab tab;
        QStringList sent;
        QObject::connect(&tab, &VehicleTab::commandRequested, [&](const QString &c) {
            sent.append(c);
        });

        auto *hb = tab.findChild<QPushButton *>("handbrakeBtn");
        QVERIFY(hb != nullptr);
        QVERIFY(hb->isCheckable());
        QVERIFY(!hb->isChecked());
        QCOMPARE(hb->text(), QString("Handbrake: OFF"));

        hb->click();
        QVERIFY(hb->isChecked());
        QCOMPARE(hb->text(), QString("Handbrake: ON"));
        QCOMPARE(sent.last(), QString("HANDBRAKE 1"));

        hb->click();
        QVERIFY(!hb->isChecked());
        QCOMPARE(hb->text(), QString("Handbrake: OFF"));
        QCOMPARE(sent.last(), QString("HANDBRAKE 0"));

        auto *lang = tab.findChild<QComboBox *>("canLangCombo");
        QVERIFY(lang != nullptr);
        QCOMPARE(lang->count(), 6);
        QCOMPARE(lang->currentIndex(), 0);

        const QStringList expectedLangCmds = {
            QString("LANG 1 0"),
            QString("LANG 1 9"),
            QString("LANG 1 6"),
            QString("LANG 1 13"),
            QString("LANG 1 5"),
        };
        for (int i = 1; i <= 5; ++i) {
            lang->setCurrentIndex(i);
            QCOMPARE(sent.last(), expectedLangCmds[i - 1]);
        }
        lang->setCurrentIndex(0);
        QCOMPARE(sent.last(), QString("LANG 0 0"));

        // Verify resetForReboot silently resets both controls without emitting commands
        hb->click();
        QVERIFY(hb->isChecked());
        QCOMPARE(hb->text(), QString("Handbrake: ON"));
        lang->setCurrentIndex(2);
        sent.clear();

        tab.resetForReboot();
        QVERIFY(!hb->isChecked());
        QCOMPARE(hb->text(), QString("Handbrake: OFF"));
        QCOMPARE(lang->currentIndex(), 0);
        QVERIFY(sent.isEmpty());
    }

    void testVehicleTabAuxEcallAndSafeCodeControls() {
        VehicleTab tab;
        QStringList sent;
        connect(&tab, &VehicleTab::commandRequested, &tab, [&](const QString &c) {
            sent.append(c);
        });

        auto *auxBtn = tab.findChild<QPushButton *>("auxBtn");
        auto *ecallBtn = tab.findChild<QPushButton *>("ecallBtn");
        auto *safeCodeBtn = tab.findChild<QPushButton *>("safeCodeBtn");
        QVERIFY(auxBtn != nullptr);
        QVERIFY(ecallBtn != nullptr);
        QVERIFY(safeCodeBtn != nullptr);

        QVERIFY(auxBtn->isCheckable());
        QVERIFY(ecallBtn->isCheckable());
        QVERIFY(safeCodeBtn->isCheckable());
        QVERIFY(!auxBtn->isChecked());
        QVERIFY(!ecallBtn->isChecked());
        QVERIFY(!safeCodeBtn->isChecked());

        auxBtn->click();
        QVERIFY(auxBtn->isChecked());
        QCOMPARE(sent.last(), QString("AUX 1"));
        auxBtn->click();
        QVERIFY(!auxBtn->isChecked());
        QCOMPARE(sent.last(), QString("AUX 0"));

        ecallBtn->click();
        QVERIFY(ecallBtn->isChecked());
        QCOMPARE(sent.last(), QString("ECALL 1"));
        ecallBtn->click();
        QVERIFY(!ecallBtn->isChecked());
        QCOMPARE(sent.last(), QString("ECALL 0"));

        safeCodeBtn->click();
        QVERIFY(safeCodeBtn->isChecked());
        QCOMPARE(sent.last(), QString("SAFECODE 1"));
        safeCodeBtn->click();
        QVERIFY(!safeCodeBtn->isChecked());
        QCOMPARE(sent.last(), QString("SAFECODE 0"));

        // resetForReboot silently unchecks all three without emitting commands
        auxBtn->click();
        ecallBtn->click();
        safeCodeBtn->click();
        QVERIFY(auxBtn->isChecked());
        QVERIFY(ecallBtn->isChecked());
        QVERIFY(safeCodeBtn->isChecked());
        sent.clear();

        tab.resetForReboot();
        QVERIFY(!auxBtn->isChecked());
        QVERIFY(!ecallBtn->isChecked());
        QVERIFY(!safeCodeBtn->isChecked());
        QVERIFY(sent.isEmpty());
    }

    void testVipClientAsyncBacklightAudioAndEvtDoNotStealReplies() {
        QTcpServer srv;
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));

        QTcpSocket *serverSide = nullptr;
        connect(&srv, &QTcpServer::newConnection, &srv, [&]() {
            serverSide = srv.nextPendingConnection();
        });

        VipClient cli;
        QSignalSpy blSpy(&cli, &VipClient::backlightChanged);
        QSignalSpy audioSpy(&cli, &VipClient::audioStateChanged);
        QSignalSpy logSpy(&cli, &VipClient::logAppended);

        QString auxReply;
        QVERIFY(cli.sendCommand("AUX 1", [&](const QString &r) { auxReply = r; }));

        cli.connectToServer("127.0.0.1", srv.serverPort());
        QTRY_VERIFY_WITH_TIMEOUT(serverSide != nullptr, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(serverSide->bytesAvailable() >= 6, 2000);
        QCOMPARE(serverSide->readAll(), QByteArray("AUX 1\n"));

        serverSide->write(
            "BACKLIGHT 0\n"
            "AUDIO VOL=18 MUTE=1 BAL=12 FAD=6 BASS=11 MID=7 TREB=14\n"
            "EVT TUNER_TRACE 8750\n"
            "USB_PWR cmd=0x02 val=1\n"
            "DISP_PWR cmd=0x04 val=0\n"
            "BACKLIGHT 1\n");
        serverSide->flush();

        QTRY_COMPARE_WITH_TIMEOUT(blSpy.count(), 2, 2000);
        QCOMPARE(blSpy.at(0).at(0).toBool(), false);
        QCOMPARE(blSpy.at(1).at(0).toBool(), true);
        QCOMPARE(audioSpy.count(), 1);
        QCOMPARE(audioSpy.at(0).at(0).toString(), QString("VOL=18 MUTE=1 BAL=12 FAD=6 BASS=11 MID=7 TREB=14"));
        QVERIFY(auxReply.isEmpty());
        QVERIFY(cli.logLines().contains("EVT TUNER_TRACE 8750"));
        QVERIFY(cli.logLines().contains("USB_PWR cmd=0x02 val=1"));
        QVERIFY(cli.logLines().contains("DISP_PWR cmd=0x04 val=0"));
        QVERIFY(logSpy.count() >= 6);

        serverSide->write("OK AUX\n");
        serverSide->flush();
        QTRY_COMPARE_WITH_TIMEOUT(auxReply, QString("OK AUX"), 2000);
        QVERIFY(cli.isConnected());
    }

    void testRfbWidgetBacklightDimmingAndMainWindowStatusReadout() {
        // 1. Verify RfbScreenWidget draws a dim overlay when backlight is off over rendered framebuffer
        QTcpServer rfbSrv;
        QVERIFY(rfbSrv.listen(QHostAddress::LocalHost, 0));
        QTcpSocket *rfbPeer = nullptr;
        connect(&rfbSrv, &QTcpServer::newConnection, &rfbSrv, [&]() {
            rfbPeer = rfbSrv.nextPendingConnection();
        });

        RfbScreenWidget screen;
        QVERIFY(screen.isBacklightOn());
        screen.show();
        screen.connectToServer("127.0.0.1", rfbSrv.serverPort());
        QTRY_VERIFY_WITH_TIMEOUT(rfbPeer != nullptr, 2000);

        rfbPeer->write("RFB 003.008\n");
        rfbPeer->flush();
        QTRY_VERIFY_WITH_TIMEOUT(rfbPeer->bytesAvailable() >= 12, 2000);
        rfbPeer->readAll();

        QByteArray secTypes;
        secTypes.append(char(1));
        secTypes.append(char(1));
        rfbPeer->write(secTypes);
        rfbPeer->flush();
        QTRY_VERIFY_WITH_TIMEOUT(rfbPeer->bytesAvailable() >= 1, 2000);
        rfbPeer->readAll();

        rfbPeer->write(QByteArray(4, '\0'));
        rfbPeer->flush();
        QTRY_VERIFY_WITH_TIMEOUT(rfbPeer->bytesAvailable() >= 1, 2000);
        rfbPeer->readAll();

        QByteArray srvInit;
        appendU16BE(srvInit, 8);
        appendU16BE(srvInit, 4);
        srvInit.append(QByteArray(16, '\0'));
        appendU32BE(srvInit, 4);
        srvInit.append("QEMU");
        rfbPeer->write(srvInit);
        rfbPeer->flush();
        QTRY_VERIFY_WITH_TIMEOUT(screen.isConnected(), 2000);

        QByteArray fbu;
        fbu.append(char(0));
        fbu.append(char(0));
        appendU16BE(fbu, 1);
        appendU16BE(fbu, 0); appendU16BE(fbu, 0);
        appendU16BE(fbu, 8); appendU16BE(fbu, 4);
        appendS32BE(fbu, 0);
        const quint32 whiteLe = qToLittleEndian<quint32>(0x00FFFFFFu);
        for (int i = 0; i < 32; ++i) {
            fbu.append(reinterpret_cast<const char *>(&whiteLe), 4);
        }
        rfbPeer->write(fbu);
        rfbPeer->flush();
        QTest::qWait(40);

        const QImage brightImg = screen.grab().toImage();
        const QColor brightPx = brightImg.pixelColor(brightImg.width() / 2, brightImg.height() / 2);
        QVERIFY2(brightPx.red() >= 240 && brightPx.green() >= 240 && brightPx.blue() >= 240,
                 qPrintable(QString("Expected bright white pixel, got %1,%2,%3")
                                .arg(brightPx.red()).arg(brightPx.green()).arg(brightPx.blue())));

        screen.setBacklightOn(false);
        QVERIFY(!screen.isBacklightOn());
        QTest::qWait(40);
        const QImage dimImg = screen.grab().toImage();
        const QColor dimPx = dimImg.pixelColor(dimImg.width() / 2, dimImg.height() / 2);
        QVERIFY2(dimPx.red() <= 100 && dimPx.green() <= 100 && dimPx.blue() <= 100,
                 qPrintable(QString("Expected dimmed pixel <= 100, got %1,%2,%3")
                                .arg(dimPx.red()).arg(dimPx.green()).arg(dimPx.blue())));

        screen.setBacklightOn(true);
        QVERIFY(screen.isBacklightOn());
        QTest::qWait(40);
        const QImage restoredImg = screen.grab().toImage();
        const QColor restoredPx = restoredImg.pixelColor(restoredImg.width() / 2, restoredImg.height() / 2);
        QVERIFY(restoredPx.red() >= 240);

        // 2. Verify MainWindow updates screen backlight, status bar readout, preserves statusBadge, and resets on reboot
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QTcpServer vipSrv;
        QVERIFY(vipSrv.listen(QHostAddress::LocalHost, 0));
        QTcpSocket *vipPeer = nullptr;
        QByteArray vipRx;
        connect(&vipSrv, &QTcpServer::newConnection, &vipSrv, [&]() {
            vipPeer = vipSrv.nextPendingConnection();
            connect(vipPeer, &QTcpSocket::readyRead, vipPeer, [&]() {
                vipRx.append(vipPeer->readAll());
                while (true) {
                    const int nl = vipRx.indexOf('\n');
                    if (nl < 0) break;
                    const QByteArray cmd = vipRx.left(nl).trimmed();
                    vipRx.remove(0, nl + 1);
                    if (cmd == "PING") {
                        vipPeer->write("PONG rcd330-vip\n");
                    } else if (!cmd.isEmpty()) {
                        vipPeer->write("OK\n");
                    }
                    vipPeer->flush();
                }
            });
        });

        GuiConfig cfg;
        cfg.fwName = "5624_VW";
        cfg.codingFile = dir.filePath("mw_phase3_coding.json");
        cfg.codingScript = QDir(QStringLiteral(RCD330_REPO_ROOT)).filePath("tools/rcd330_coding.py");
        cfg.vipHost = "127.0.0.1";
        cfg.vipPort = vipSrv.serverPort();
        cfg.vncHost = "127.0.0.1";
        cfg.vncPort = 1; // offline unused port
        cfg.autoConnect = true;

        MainWindow win(cfg);
        win.show();
        auto *badge = win.findChild<QLabel *>("statusBadge");
        QVERIFY(badge != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(badge->text(), QString("Display ...  |  VIP Connected"), 3000);

        auto *mwScreen = win.findChild<RfbScreenWidget *>();
        QVERIFY(mwScreen != nullptr);
        QVERIFY(mwScreen->isBacklightOn());

        auto *audioStatus = win.findChild<QLabel *>("audioBacklightStatus");
        QVERIFY(audioStatus != nullptr);

        vipPeer->write("BACKLIGHT 0\nAUDIO VOL=14 MUTE=0 BAL=9 FAD=9 BASS=9 MID=9 TREB=9\n");
        vipPeer->flush();
        QTRY_VERIFY_WITH_TIMEOUT(!mwScreen->isBacklightOn(), 2000);
        QCOMPARE(badge->text(), QString("Display ...  |  VIP Connected"));
        QVERIFY(audioStatus->text().contains("OFF"));
        QVERIFY(audioStatus->text().contains("VOL=14 MUTE=0"));

        vipPeer->write("REBOOT POWER_10S\n");
        vipPeer->flush();
        QTRY_VERIFY_WITH_TIMEOUT(mwScreen->isBacklightOn(), 2000);
        QCOMPARE(audioStatus->text(), QString("Backlight: ON  |  Audio: --"));
        auto *vehTab = win.findChild<VehicleTab *>();
        QVERIFY(vehTab != nullptr);
        QVERIFY2(vehTab->minimumSizeHint().height() <= 362,
                 qPrintable(QString("VehicleTab min height too tall: %1")
                                .arg(vehTab->minimumSizeHint().height())));
    }

    void testMqbCarTabCommandsAndRebootReset() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        GuiConfig cfg;
        cfg.fwName = "5532_MQB";
        cfg.codingFile = dir.filePath("mqb_car_coding.json");
        cfg.codingScript = QDir(QStringLiteral(RCD330_REPO_ROOT)).filePath("tools/rcd330_coding.py");
        cfg.autoConnect = false;

        MainWindow win(cfg);
        auto *dock = win.findChild<QTabWidget *>();
        QVERIFY(dock != nullptr);
        QCOMPARE(dock->count(), 4);
        QCOMPARE(dock->tabText(3), QString("MQB Car (BAP)"));

        MqbCarTab tab;
        QVERIFY2(tab.minimumSizeHint().height() <= 362,
                 qPrintable(QString("MqbCarTab min height too tall: %1")
                                .arg(tab.minimumSizeHint().height())));

        QStringList cmds;
        connect(&tab, &MqbCarTab::commandRequested, &tab, [&](const QString &c) { cmds << c; });

        // 1. Range slider
        auto *rangeSlider = tab.findChild<QSlider *>("carRangeSlider");
        QVERIFY(rangeSlider != nullptr);
        rangeSlider->setValue(640);
        QCOMPARE(cmds.last(), QString("CAR_RANGE 640"));

        // 2. Trip Apply button
        auto *bankCombo = tab.findChild<QComboBox *>("carTripBankCombo");
        auto *distSpin = tab.findChild<QSpinBox *>("carTripDistSpin");
        auto *timeSpin = tab.findChild<QSpinBox *>("carTripTimeSpin");
        auto *spdSpin = tab.findChild<QSpinBox *>("carTripSpdSpin");
        auto *consSlider = tab.findChild<QSlider *>("carConsSlider");
        auto *applyBtn = tab.findChild<QPushButton *>("carTripApplyBtn");
        QVERIFY(bankCombo && distSpin && timeSpin && spdSpin && consSlider && applyBtn);
        bankCombo->setCurrentIndex(1);
        distSpin->setValue(125);
        timeSpin->setValue(95);
        spdSpin->setValue(78);
        consSlider->setValue(64);
        cmds.clear();
        applyBtn->click();
        QCOMPARE(cmds, QStringList({"CAR_TRIP 1 1250 95 780 64"}));

        // 3. Live Drive toggle
        auto *liveBtn = tab.findChild<QPushButton *>("carLiveDriveBtn");
        QVERIFY(liveBtn != nullptr);
        cmds.clear();
        liveBtn->click();
        QCOMPARE(cmds.last(), QString("CAR_DRIVE 1"));
        liveBtn->click();
        QCOMPARE(cmds.last(), QString("CAR_DRIVE 0"));

        // 4. Start-Stop combo (VW reason codes: 48=0x30 Climate/Temp, 52=0x34 Power high)
        //    and status note explaining stock MQB RCD 330 has no fault-list UI.
        auto *ssCombo = tab.findChild<QComboBox *>("carSsCombo");
        auto *stNote = tab.findChild<QLabel *>("carStatusNoteLabel");
        QVERIFY(ssCombo && stNote);
        QVERIFY(tab.findChild<QPushButton *>("carWarnWasherBtn") == nullptr);
        QVERIFY(tab.findChild<QComboBox *>("carTpmsCombo") == nullptr);
        cmds.clear();
        ssCombo->setCurrentIndex(2);
        QCOMPARE(cmds.last(), QString("CAR_SS 4 48"));
        ssCombo->setCurrentIndex(3);
        QCOMPARE(cmds.last(), QString("CAR_SS 4 52"));

        // 6. Service presets
        cmds.clear();
        auto *svcFresh = tab.findChild<QPushButton *>("carSvcFreshBtn");
        auto *svcSoon = tab.findChild<QPushButton *>("carSvcSoonBtn");
        auto *svcOver = tab.findChild<QPushButton *>("carSvcOverdueBtn");
        QVERIFY(svcFresh && svcSoon && svcOver);
        svcFresh->click();
        svcSoon->click();
        svcOver->click();
        QCOMPARE(cmds, QStringList({"CAR_SVC 15000 365 30000 730",
                                    "CAR_SVC 500 14 500 14",
                                    "CAR_SVC 0 0 0 0"}));

        // 7. Climate & seats
        auto *flSlider = tab.findChild<QSlider *>("carClimFlSlider");
        auto *frSlider = tab.findChild<QSlider *>("carClimFrSlider");
        auto *fanSlider = tab.findChild<QSlider *>("carClimFanSlider");
        auto *autoBtn = tab.findChild<QPushButton *>("carClimAutoBtn");
        auto *acBtn = tab.findChild<QPushButton *>("carClimAcBtn");
        auto *syncBtn = tab.findChild<QPushButton *>("carClimSyncBtn");
        auto *auxBtn = tab.findChild<QPushButton *>("carClimAuxBtn");
        auto *seatL = tab.findChild<QComboBox *>("carSeatLCombo");
        auto *seatR = tab.findChild<QComboBox *>("carSeatRCombo");
        QVERIFY(flSlider && frSlider && fanSlider && autoBtn && acBtn && syncBtn && auxBtn && seatL && seatR);
        flSlider->setValue(44);
        frSlider->setValue(42);
        fanSlider->setValue(4);
        syncBtn->click();
        seatL->setCurrentIndex(2);
        seatR->setCurrentIndex(1);
        QCOMPARE(cmds.last(), QString("CAR_CLIM 44 42 4 7 2 1"));

        // 8. FPA mode buttons (5532 HMI 0x29b514: 1=Comfort, 2=Normal, 3=Sport, 5=Eco, 7=Indiv)
        cmds.clear();
        for (const char *name : {"carFpaEcoBtn", "carFpaNormalBtn", "carFpaSportBtn",
                                 "carFpaComfortBtn", "carFpaIndivBtn"}) {
            auto *btn = tab.findChild<QPushButton *>(name);
            QVERIFY2(btn != nullptr, name);
            btn->click();
        }
        QCOMPARE(cmds, QStringList({"CAR_FPA 5", "CAR_FPA 2", "CAR_FPA 3",
                                    "CAR_FPA 1", "CAR_FPA 7"}));

        // 9. resetForReboot restores defaults while emitting ZERO signals
        cmds.clear();
        QSignalSpy spy(&tab, &MqbCarTab::commandRequested);
        tab.resetForReboot();
        QCOMPARE(spy.count(), 0);
        QCOMPARE(cmds.size(), 0);
        QCOMPARE(rangeSlider->value(), 520);
        QCOMPARE(flSlider->value(), 43);
        QCOMPARE(frSlider->value(), 43);
        QCOMPARE(fanSlider->value(), 3);
        QCOMPARE(seatL->currentIndex(), 0);
        QCOMPARE(seatR->currentIndex(), 0);
        QVERIFY(!liveBtn->isChecked());
        QCOMPARE(ssCombo->currentIndex(), 0);
    }
};

QTEST_MAIN(TestRcd330Gui)
#include "test_rcd330_gui.moc"
