#include "AeroraSurfaceCoverageExtensionTest.h"

#include <QtCore/QRegularExpression>
#include <QtCore/QStringList>
#include <QtTest/QTest>

#include "AeroraMissionExtension.h"
#include "AeroraSurfaceCoverageComplexItem.h"
#include "AeroraSurfaceCoverageExtension.h"

namespace {

/// Empties the registry on both sides of a registration.
///
/// The registry keeps a raw pointer with no unregister, so a test that registers a stack-allocated
/// extension has to clear before that object dies. Construct this *after* the extension so the
/// destruction order puts the clear first.
class ScopedRegistration
{
public:
    ScopedRegistration() { AeroraMissionExtensionRegistry::instance()->clear(); }

    ~ScopedRegistration() { AeroraMissionExtensionRegistry::instance()->clear(); }

    ScopedRegistration(const ScopedRegistration&) = delete;
    ScopedRegistration& operator=(const ScopedRegistration&) = delete;
};

}  // namespace

void AeroraSurfaceCoverageExtensionTest::_claimsTheDisplayNameAndThePlanFileKey()
{
    const AeroraSurfaceCoverageExtension extension;
    const QStringList names = extension.complexMissionItemNames();

    const QString display = QString::fromLatin1(AeroraSurfaceCoverageComplexItem::canonicalName);
    const QString planKey = QString::fromLatin1(AeroraSurfaceCoverageComplexItem::jsonComplexItemTypeValue);

    QVERIFY2(names.contains(display), "without the display name the pattern menu cannot create the item");
    QVERIFY2(names.contains(planKey), "without the plan-file key every saved plan carrying this item fails to load");
    QCOMPARE(names.count(), 2);

    // The two must differ, or the separation this test exists to protect is vacuous.
    QVERIFY(display != planKey);
}

void AeroraSurfaceCoverageExtensionTest::_exposesOnlyTheDisplayNameToThePatternMenu()
{
    const AeroraSurfaceCoverageExtension extension;
    const QStringList visible = extension.operatorVisibleItemNames();

    QCOMPARE(visible.count(), 1);
    QCOMPARE(visible.first(), QString::fromLatin1(AeroraSurfaceCoverageComplexItem::canonicalName));

    // The plan-file key is an internal identifier. An operator must never be offered it as a
    // pattern, which is why operatorVisibleItemNames() is separate from the dispatch set.
    QVERIFY(!visible.contains(QString::fromLatin1(AeroraSurfaceCoverageComplexItem::jsonComplexItemTypeValue)));
}

void AeroraSurfaceCoverageExtensionTest::_refusesANameItDoesNotClaim()
{
    AeroraSurfaceCoverageExtension extension;

    // Returning nullptr for an unclaimed name is required rather than optional: the registry relies
    // on it to stop one extension answering for another's item. A null master controller is safe
    // here precisely because the name check happens before anything is constructed.
    QVERIFY(extension.createComplexMissionItem(QStringLiteral("SomeOtherPattern"), nullptr, false) == nullptr);
    QVERIFY(extension.createComplexMissionItem(QString(), nullptr, false) == nullptr);
}

void AeroraSurfaceCoverageExtensionTest::_declaresTheSevenCommandsTheRecordSettles()
{
    const AeroraSurfaceCoverageExtension extension;

    // Transcribed from DG-MIS.mission-command-set, in the order that record lists them. Asserted as
    // an ordered comparison rather than as a set so a command silently dropped from the middle
    // fails here, which a contains() check per command would not catch.
    const QList<MAV_CMD> settled = {
        MAV_CMD_NAV_WAYPOINT,          MAV_CMD_DO_CHANGE_SPEED,     MAV_CMD_DO_SET_CAM_TRIGG_DIST,
        MAV_CMD_DO_SET_ACTUATOR,       MAV_CMD_DO_SET_SERVO,        MAV_CMD_DO_SET_ROI_LOCATION,
        MAV_CMD_NAV_LOITER_TIME,
    };

    QCOMPARE(extension.missionCommandSet(), settled);

    // The set is the pattern's, not the firmware's. These three are what an operator needs to plan
    // a flight at all, the record settles none of them, and a reader who mistook this for the
    // supported-command set would hand it to FirmwarePlugin::supportedMissionCommands() and remove
    // them from the Plan view. Asserting their absence states that this list is not that one.
    for (const MAV_CMD flightCommand : {MAV_CMD_NAV_TAKEOFF, MAV_CMD_NAV_LAND, MAV_CMD_NAV_RETURN_TO_LAUNCH}) {
        QVERIFY(!extension.missionCommandSet().contains(flightCommand));
    }
}

void AeroraSurfaceCoverageExtensionTest::_registersWithTheRegistryUnderBothNames()
{
    AeroraMissionExtensionRegistry* const registry = AeroraMissionExtensionRegistry::instance();

    // Declaration order is load-bearing. registerExtension() does not take ownership and the
    // registry has no unregister, so it holds a raw pointer until clear(). The extension must
    // therefore outlive the guard that clears it: declared first, destroyed last. Reversing these
    // two lines leaves the registry pointing at freed stack for the moment between, which crashed
    // this suite with no QTest output at all and no assertion to read.
    AeroraSurfaceCoverageExtension extension;
    const ScopedRegistration scope;

    QVERIFY(registry->registerExtension(&extension));
    QVERIFY(registry->extensionIds().contains(QString::fromLatin1(AeroraSurfaceCoverageExtension::extensionIdValue)));

    const QStringList dispatch = registry->complexMissionItemNames();
    QVERIFY(dispatch.contains(QString::fromLatin1(AeroraSurfaceCoverageComplexItem::canonicalName)));
    QVERIFY(dispatch.contains(QString::fromLatin1(AeroraSurfaceCoverageComplexItem::jsonComplexItemTypeValue)));

    // The menu set stays narrow even though the dispatch set is wide.
    QCOMPARE(registry->operatorVisibleItemNames().count(), 1);

    // A second extension claiming the same item names is a build defect and must be refused at
    // registration rather than resolved by order.
    //
    // The refusal logs a warning, and UnitTest fails a test on an unexpected one, so the
    // expectation is declared rather than the warning suppressed globally. Without this the suite
    // fails with no assertion to read, which is how it presented before the cause was found.
    ignoreLogMessage("Aerora.Mission", QtWarningMsg,
                     QRegularExpression(QStringLiteral("rejecting duplicate mission extension id")));

    AeroraSurfaceCoverageExtension duplicate;
    QVERIFY(!registry->registerExtension(&duplicate));

    // Declared, which is what AERORA-MISSION-REQ-005 asks for: stated rather than left to the empty
    // default FirmwarePlugin reads as "everything supported".
    QVERIFY(registry->isMissionCommandSetDeclared());
    QCOMPARE(registry->declaredMissionCommandSet().count(), 7);

    // The duplicate was refused above, so the union across extensions is still one extension's
    // seven. A registry that had accepted it would report fourteen or would have de-duplicated
    // them into seven by accident; the count alone cannot tell those apart, so the id list is what
    // this checks.
    QCOMPARE(registry->extensionIds().count(), 1);
}

void AeroraSurfaceCoverageExtensionTest::_reofferingTheSameExtensionSucceedsSilently()
{
    AeroraMissionExtensionRegistry* const registry = AeroraMissionExtensionRegistry::instance();

    // Declared before the guard for the reason _registersWithTheRegistryUnderBothNames() records.
    AeroraSurfaceCoverageExtension extension;
    const ScopedRegistration scope;

    QVERIFY(registry->registerExtension(&extension));
    QCOMPARE(registry->extensionIds().count(), 1);

    // No ignoreLogMessage() here, and that absence is the assertion. UnitTest fails a test on an
    // unexpected warning, so a second offer that warned would fail this line's test rather than
    // pass it quietly -- which is what AeroraCorePlugin::init() did on every station boot after the
    // first, telling the operator the Plan view had no Aerora pattern when it had one.
    QVERIFY(registry->registerExtension(&extension));

    // Re-offering registers nothing further: the dispatch set must not gain a second copy of each
    // name, or createComplexMissionItem() would have two claimants to choose between.
    QCOMPARE(registry->extensionIds().count(), 1);
    QCOMPARE(registry->complexMissionItemNames().count(), 2);
    QCOMPARE(registry->operatorVisibleItemNames().count(), 1);
}

UT_REGISTER_TEST(AeroraSurfaceCoverageExtensionTest, TestLabel::Unit)
