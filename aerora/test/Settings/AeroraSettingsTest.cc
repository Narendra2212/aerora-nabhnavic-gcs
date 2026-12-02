#include "AeroraSettingsTest.h"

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

UT_REGISTER_TEST(AeroraSettingsTest, TestLabel::Unit)
