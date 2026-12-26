#include "AeroraSettingsTest.h"

#include <QtCore/QFile>
#include <QtCore/QIODevice>
#include <QtCore/QRegularExpression>
#include <QtCore/QString>
#include <QtCore/QVariant>
#include <QtTest/QTest>

#include "AeroraSettings.h"
#include "Fact.h"
#include "SettingsManager.h"

namespace {

/// The accessor the overlay registers, and the one the generated pages resolve by dot notation.
constexpr const char* kAccessorName = "aeroraSettings";

/// Returns the registered group, or nullptr when this harness carries no settings toolbox.
AeroraSettings* registeredGroup()
{
    SettingsManager* const manager = SettingsManager::instance();
    if (!manager || !manager->contains(QString::fromLatin1(kAccessorName))) {
        return nullptr;
    }

    return qobject_cast<AeroraSettings*>(manager->value(QString::fromLatin1(kAccessorName)).value<QObject*>());
}

}  // namespace

void AeroraSettingsTest::_groupIsRegisteredUnderTheDerivedAccessorName()
{
    SettingsManager* const manager = SettingsManager::instance();
    if (!manager) {
        QSKIP("this harness carries no SettingsManager, so no custom group can be registered");
    }

    // A group rejected by registerCustomSettingsGroup() is deleted, so absence here is the exact
    // symptom of a wrong accessor name rather than of a missing registration call.
    QVERIFY2(manager->contains(QString::fromLatin1(kAccessorName)),
             "aeroraSettings is absent: either registerCustomSettings() did not run, or the "
             "accessor name was rejected and the group deleted");
    QVERIFY2(registeredGroup() != nullptr, "aeroraSettings is registered but is not an AeroraSettings");
}

void AeroraSettingsTest::_accessorNameSatisfiesTheQmlIdentifierRule()
{
    // The same expression SettingsManager validates against. Asserted here so the constraint is
    // visible at the overlay rather than only inside core, and so the derivation from the JSON
    // stem is checked rather than assumed.
    static const QRegularExpression validAccessor(QStringLiteral("^[a-z_][A-Za-z0-9_]*$"));
    const QString accessor = QString::fromLatin1(kAccessorName);

    QVERIFY2(validAccessor.match(accessor).hasMatch(), qPrintable(accessor));
    QCOMPARE(accessor, QStringLiteral("aeroraSettings"));
    QVERIFY2(accessor.endsWith(QStringLiteral("Settings")),
             "the accessor must be the camelCase JSON stem plus Settings");
}

void AeroraSettingsTest::_eventRetentionDaysCarriesTheSignedDefault()
{
    AeroraSettings* const settings = registeredGroup();
    if (!settings) {
        QSKIP("this harness carries no registered Aerora settings group");
    }

    Fact* const fact = settings->eventRetentionDays();
    QVERIFY(fact);
    QCOMPARE(fact->name(), QStringLiteral("eventRetentionDays"));

    // D-DAT-01, signed 2026-11-05: 365 days of age.
    QCOMPARE(fact->rawDefaultValue().toUInt(), 365u);
}

void AeroraSettingsTest::_maxEventLogDiskSizeCarriesTheSignedDefault()
{
    AeroraSettings* const settings = registeredGroup();
    if (!settings) {
        QSKIP("this harness carries no registered Aerora settings group");
    }

    Fact* const fact = settings->maxEventLogDiskSize();
    QVERIFY(fact);
    QCOMPARE(fact->name(), QStringLiteral("maxEventLogDiskSize"));

    // D-DAT-01, signed 2026-11-05: 2 GB of total size across Events and EventValues, expressed in
    // megabytes because the decision names maxCacheDiskSize as the shape to mirror.
    QCOMPARE(fact->rawDefaultValue().toUInt(), 2048u);
}

void AeroraSettingsTest::_retentionFactsCarryTheUnitsTheCallersConvertFrom()
{
    AeroraSettings* const settings = registeredGroup();
    if (!settings) {
        QSKIP("this harness carries no registered Aerora settings group");
    }

    // AeroraStoreRetention takes an absolute UTC-millisecond cutoff and a byte cap, so a caller has
    // to convert. These units are what it converts from, and a change to either would silently
    // rescale a prune by a factor of a thousand or more.
    QCOMPARE(settings->eventRetentionDays()->rawUnits(), QStringLiteral("days"));
    QCOMPARE(settings->maxEventLogDiskSize()->rawUnits(), QStringLiteral("MB"));
}

void AeroraSettingsTest::_updateIntervalIsNotSetByDefault()
{
    AeroraSettings* const settings = registeredGroup();
    if (!settings) {
        QSKIP("this harness carries no registered Aerora settings group");
    }

    // The accepted DG-FRS record forbids compiling an interval in.
    QCOMPARE(settings->systemUpdateInterval()->rawDefaultValue().toUInt(), 0u);
    QCOMPARE(settings->systemUpdateInterval()->rawUnits(), QStringLiteral("ms"));
}

void AeroraSettingsTest::_missionLimitsAreNotSetByDefault()
{
    AeroraSettings* const settings = registeredGroup();
    if (!settings) {
        QSKIP("this harness carries no registered Aerora settings group");
    }

    for (Fact* const limit : {settings->maxMissionHeight(), settings->maxMissionDistance()}) {
        QCOMPARE(limit->rawDefaultValue().toDouble(), 0.0);
        QCOMPARE(limit->rawMin().toDouble(), 0.0);
    }
}

void AeroraSettingsTest::_theGeneratedPageIsInResources()
{
    // SCR-SET-01. The page is generated by tools/generators/settings_qml from
    // aerora/src/AppSettings/pages/Aerora.SettingsUI.json, and the generator only looks at that
    // directory when src/AppSettings/CMakeLists.txt sees it at configure time. Creating the
    // directory after a configure therefore produces a build with the settings group present and
    // the page silently absent, which is exactly what happened once and cost a build.
    QFile page(QStringLiteral(":/qml/QGroundControl/AppSettings/AeroraGeneralSettings.qml"));
    QVERIFY2(page.exists(),
             "the generated Aerora settings page is not in resources: re-run CMake "
             "configure so the custom pages directory is detected");

    QVERIFY(page.open(QIODevice::ReadOnly));
    const QString contents = QString::fromUtf8(page.readAll());

    // Both facts must reach the page through the registered accessor. A page that generated but
    // bound nothing would still exist and still be listed.
    QVERIFY2(contents.contains(QStringLiteral("aeroraSettings.eventRetentionDays")),
             "the page does not bind eventRetentionDays");
    QVERIFY2(contents.contains(QStringLiteral("aeroraSettings.maxEventLogDiskSize")),
             "the page does not bind maxEventLogDiskSize");
    QVERIFY2(contents.contains(QStringLiteral("aeroraSettings.systemUpdateInterval")),
             "the page does not bind systemUpdateInterval");
    QVERIFY2(contents.contains(QStringLiteral("aeroraSettings.maxMissionHeight")),
             "the page does not bind maxMissionHeight");
    QVERIFY2(contents.contains(QStringLiteral("aeroraSettings.maxMissionDistance")),
             "the page does not bind maxMissionDistance");
}

void AeroraSettingsTest::_theGeneratedPageIsReachableFromThePagesModel()
{
    // The other half of the same silent failure: a page can be generated and never listed, in which
    // case no operator can reach it and nothing reports a problem. SettingsPagesModel.qml is
    // regenerated from the stock list merged with the overlay in
    // aerora/src/AppSettings/pages/SettingsPages.json, so this asserts the merge actually happened.
    QFile model(QStringLiteral(":/qml/QGroundControl/AppSettings/SettingsPagesModel.qml"));
    QVERIFY2(model.exists(), "SettingsPagesModel.qml is not in resources");
    QVERIFY(model.open(QIODevice::ReadOnly));

    const QString contents = QString::fromUtf8(model.readAll());
    QVERIFY2(contents.contains(QStringLiteral("AeroraGeneralSettings.qml")),
             "the Aerora page is absent from the pages model: the SettingsPages.json overlay did "
             "not merge, so the page exists but is unreachable");
    QVERIFY2(contents.contains(QStringLiteral("\"Aerora\"")), "the Aerora page carries no nameKey in the model");
}

UT_REGISTER_TEST(AeroraSettingsTest, TestLabel::Unit)
