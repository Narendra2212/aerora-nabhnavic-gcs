#pragma once

#include "UnitTest.h"

/// \brief Asserts `AeroraSurfaceCoverageExtension` claims both dispatch names, exposes only the
/// display name to the pattern menu, and declares no command set.
///
/// \section both Why both names matter enough to test
///
/// The registry dispatches on `complexMissionItemNames()`, and two callers pass different names
/// into it. `MissionController::insertComplexMissionItem()` passes what an operator picked from the
/// pattern menu; `MissionController` loading a plan passes `itemObject[jsonComplexItemTypeKey]`.
/// Claim only the display name and **every saved plan carrying this item fails to load** with a
/// warning and no operator-visible reason. Claim only the plan key and the menu offers an internal
/// identifier. Both failures are quiet, so both directions are asserted here.
///
/// \section twice Why registering twice is asserted separately from registering a duplicate
///
/// The registry is an application static and `AeroraCorePlugin::init()` runs once per booted
/// station, so a process booting more than one offers the same extension again. Every QML UI test
/// boots one per test function, and all three of them failed on the warning that offering produced:
/// `init()` reported that the Plan view would offer no Aerora pattern, on a registry where the
/// pattern was registered. The id check must still refuse a *different* object claiming the same
/// id, so the two cases are asserted as the separate outcomes they are.
///
/// \section commands Why the command set is asserted as an ordered list and by what it excludes
///
/// `FirmwarePlugin::supportedMissionCommands()` reads an empty list as "every command supported",
/// which `AERORA-MISSION-REQ-005` forbids relying on, so the set is declared rather than left
/// empty. It is the seven `DG-MIS.mission-command-set` settles, compared in that record's own order
/// so a command dropped from the middle fails rather than passing a per-command `contains()`.
///
/// The exclusions are asserted too, and they are the more important half. Every one of the seven
/// carries a Surface Coverage `missionNeed`; the record settles nothing about take-off, landing or
/// return to launch because the pattern does none of them. A reader who took this for the
/// *firmware's* supported set and handed it to `supportedMissionCommands()` would remove those
/// three from the Plan view, leaving an operator unable to plan a return to launch.
/// `APMFirmwarePlugin` declares over thirty for comparison. Asserting the three are absent is what
/// states, in the test rather than only in a comment, that this list is not that one.
class AeroraSurfaceCoverageExtensionTest : public UnitTest
{
    Q_OBJECT

private slots:
    void _claimsTheDisplayNameAndThePlanFileKey();
    void _exposesOnlyTheDisplayNameToThePatternMenu();
    void _refusesANameItDoesNotClaim();
    void _declaresTheSevenCommandsTheRecordSettles();
    void _registersWithTheRegistryUnderBothNames();
    void _reofferingTheSameExtensionSucceedsSilently();
};
