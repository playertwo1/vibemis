#include <QtTest>
#include <QCoreApplication>
#include <QSettings>
#include <QTemporaryDir>

#include <memory>

#include "backend/systemproperties.h"
#include "settings/streamingpreferences.h"
#include "settings/vibemissettings.h"
#include "streaming/vrrratepolicy.h"

class AllyProfileTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void detectsRogXboxAllyHardware();
    void allyHardwareDefaultsMatchProfile();
    void nonAllyDefaultsRemainUnchanged();
    void firstLaunchReloadAppliesAllyProfile();
    void savedUserChoicesArePreservedOnAlly();
    void vibemisSettingsDefaultsAndPersistence();
};

void AllyProfileTest::initTestCase()
{
    QCoreApplication::setOrganizationName(QStringLiteral("VibemisTest"));
    QCoreApplication::setApplicationName(QStringLiteral("AllyProfileTest"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
}

void AllyProfileTest::detectsRogXboxAllyHardware()
{
    // Exact DMI strings seen on ASUS ROG Xbox Ally (RC73YA)
    QVERIFY(SystemProperties::isRogXboxAllyHardware(
        QStringLiteral("RC73YA"),
        QStringLiteral("ROG Xbox Ally RC73YA_RC73YA")));
    QVERIFY(SystemProperties::isRogXboxAllyHardware(
        QStringLiteral("  rc73ya\n"),
        QString()));
    QVERIFY(SystemProperties::isRogXboxAllyHardware(
        QString(),
        QStringLiteral("ROG Xbox Ally RC73YA_RC73YA\n")));
    QVERIFY(SystemProperties::isRogXboxAllyHardware(
        QString(),
        QStringLiteral("ROG Xbox Ally")));

    // Other handhelds / empty DMI fields must not match RC73YA
    QVERIFY(!SystemProperties::isRogXboxAllyHardware(
        QStringLiteral("RC71L"),
        QStringLiteral("ROG Ally RC71L_RC71L")));
    QVERIFY(!SystemProperties::isRogXboxAllyHardware(
        QStringLiteral("RC72LA"),
        QStringLiteral("ROG Ally X RC72LA")));
    QVERIFY(!SystemProperties::isRogXboxAllyHardware(
        QStringLiteral("RC73XA"),
        QStringLiteral("ROG Xbox Ally X RC73XA")));
    QVERIFY(!SystemProperties::isRogXboxAllyHardware(
        QStringLiteral("83N0"),
        QStringLiteral("Legion Go S 8ARP1")));
    QVERIFY(!SystemProperties::isRogXboxAllyHardware(
        QStringLiteral("Jupiter"),
        QStringLiteral("Steam Deck")));
    QVERIFY(!SystemProperties::isRogXboxAllyHardware(QString(), QString()));
}

void AllyProfileTest::allyHardwareDefaultsMatchProfile()
{
    const StreamingPreferences::HardwareProfileDefaults ally =
        StreamingPreferences::defaultProfileForHardware(true);

    QCOMPARE(ally.width, 1920);
    QCOMPARE(ally.height, 1080);
    QCOMPARE(ally.fps, VrrRatePolicy::vrrRateForRefresh(120));
    QCOMPARE(ally.fps, 116);
    QVERIFY(ally.enableVsync);
    QVERIFY(ally.enableVrr);
    QVERIFY(!ally.enableHdr);
    QVERIFY(!ally.displayHdrCapability);
    QVERIFY(!ally.hdrTonemapping);
    QCOMPARE(ally.videoDecoderSelection, StreamingPreferences::VDS_AUTO);
    QCOMPARE(ally.videoCodecConfig, StreamingPreferences::VCC_AUTO);
    QCOMPARE(ally.bitrateKbps, StreamingPreferences::getDefaultBitrate(1920, 1080, 116, false));
    QCOMPARE(ally.bitrateKbps, 28000);
    QVERIFY(ally.autoAdjustBitrate);
    QVERIFY(!ally.forwardMotionControls);
    QVERIFY(!ally.enableMicrophone);
    QCOMPARE(ally.quickMenuGamepadCombo, StreamingPreferences::QMGC_SELECT_LB_RB_Y);
}

void AllyProfileTest::nonAllyDefaultsRemainUnchanged()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());

    std::unique_ptr<StreamingPreferences> prefs(StreamingPreferences::createDetached());
    prefs->reloadForHardware(false);

    QVERIFY(!prefs->isRogXboxAlly());
    QCOMPARE(prefs->width, 1280);
    QCOMPARE(prefs->height, 720);
    QCOMPARE(prefs->fps, 60);
    QVERIFY(!prefs->hasExplicitFps);
    QVERIFY(!prefs->enableVrr);
    QVERIFY(!prefs->enableHdr);
    QVERIFY(prefs->displayHdrCapability);
    QVERIFY(!prefs->hdrTonemapping);
    QCOMPARE(prefs->bitrateKbps, StreamingPreferences::getDefaultBitrate(1280, 720, 60, false));
}

void AllyProfileTest::firstLaunchReloadAppliesAllyProfile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());

    std::unique_ptr<StreamingPreferences> prefs(StreamingPreferences::createDetached());
    prefs->reloadForHardware(true);

    QVERIFY(prefs->isRogXboxAlly());
    QCOMPARE(prefs->width, 1920);
    QCOMPARE(prefs->height, 1080);
    QCOMPARE(prefs->fps, 116);
    QVERIFY(!prefs->hasExplicitFps);
    QVERIFY(prefs->enableVsync);
    QVERIFY(prefs->enableVrr);
    QVERIFY(!prefs->enableHdr);
    QVERIFY(!prefs->displayHdrCapability);
    QVERIFY(!prefs->hdrTonemapping);
    QCOMPARE(prefs->videoDecoderSelection, StreamingPreferences::VDS_AUTO);
    QCOMPARE(prefs->bitrateKbps, StreamingPreferences::getDefaultBitrate(1920, 1080, 116, false));
    QVERIFY(prefs->autoAdjustBitrate);
    QVERIFY(!prefs->forwardMotionControls);
    QVERIFY(!prefs->enableMicrophone);
    QCOMPARE(prefs->quickMenuGamepadCombo, StreamingPreferences::QMGC_SELECT_LB_RB_Y);
}

void AllyProfileTest::savedUserChoicesArePreservedOnAlly()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());

    {
        QSettings seed;
        seed.setValue(QStringLiteral("width"), 1280);
        seed.setValue(QStringLiteral("height"), 720);
        seed.setValue(QStringLiteral("fps"), 60);
        seed.setValue(QStringLiteral("bitrate"), 15000);
        seed.setValue(QStringLiteral("autoadjustbitrate"), false);
        seed.setValue(QStringLiteral("enablevrr"), false);
        seed.setValue(QStringLiteral("hdr"), true);
        seed.setValue(QStringLiteral("displayHdrCapability"), true);
        seed.setValue(QStringLiteral("hdrTonemapping"), true);
        seed.setValue(QStringLiteral("forwardmotioncontrols"), true);
        seed.setValue(QStringLiteral("enablemicrophone"), true);
        seed.setValue(QStringLiteral("videodec"), static_cast<int>(StreamingPreferences::VDS_FORCE_HARDWARE));
        seed.setValue(QStringLiteral("quickmenugamepadcombo"),
                      static_cast<int>(StreamingPreferences::QMGC_L3_R3));
        seed.sync();
    }

    std::unique_ptr<StreamingPreferences> prefs(StreamingPreferences::createDetached());
    prefs->reloadForHardware(true);

    QCOMPARE(prefs->width, 1280);
    QCOMPARE(prefs->height, 720);
    QCOMPARE(prefs->fps, 60);
    QVERIFY(prefs->hasExplicitFps);
    QCOMPARE(prefs->bitrateKbps, 15000);
    QVERIFY(!prefs->autoAdjustBitrate);
    QVERIFY(!prefs->enableVrr);
    QVERIFY(prefs->enableHdr);
    QVERIFY(prefs->displayHdrCapability);
    QVERIFY(prefs->hdrTonemapping);
    QVERIFY(prefs->forwardMotionControls);
    QVERIFY(prefs->enableMicrophone);
    QCOMPARE(prefs->videoDecoderSelection, StreamingPreferences::VDS_FORCE_HARDWARE);
    QCOMPARE(prefs->quickMenuGamepadCombo, StreamingPreferences::QMGC_L3_R3);
}

void AllyProfileTest::vibemisSettingsDefaultsAndPersistence()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString iniPath = dir.filePath(QStringLiteral("vibemis-settings.ini"));

    auto* qsettings = new QSettings(iniPath, QSettings::IniFormat);
    VibemisSettings settings(qsettings);

    settings.loadForHardware(true);
    QCOMPARE(settings.customRefreshRate(), 116.0);
    QVERIFY(settings.virtualDisplayEnabled());
    QVERIFY(!settings.fractionalRefreshRateEnabled());
    QVERIFY(!settings.resolutionScalingEnabled());

    settings.loadForHardware(false);
    QCOMPARE(settings.customRefreshRate(), 60.0);
    QVERIFY(!settings.virtualDisplayEnabled());

    // Saved explicit choices must not be overwritten by Ally defaults
    qsettings->beginGroup(QStringLiteral("ClientDisplay"));
    qsettings->setValue(QStringLiteral("customRefreshRate"), 90.0);
    qsettings->setValue(QStringLiteral("virtualDisplayEnabled"), false);
    qsettings->endGroup();
    qsettings->sync();

    settings.loadForHardware(true);
    QCOMPARE(settings.customRefreshRate(), 90.0);
    QVERIFY(!settings.virtualDisplayEnabled());
}

QTEST_GUILESS_MAIN(AllyProfileTest)

#include "tst_allyprofile.moc"
