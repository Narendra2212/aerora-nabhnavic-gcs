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
/// \section empty Why an empty command set is asserted rather than ignored
///
/// `FirmwarePlugin::supportedMissionCommands()` reads an empty list as "every command supported",
/// which `AERORA-MISSION-REQ-005` forbids relying on. The registry distinguishes "declares none"
/// from "all" through `isMissionCommandSetDeclared()`, and this extension must leave that false:
/// `DG-MIS` issues no Aerora command identifier, so there is no set to declare and a guessed one
/// would reach the firmware seam.
class AeroraSurfaceCoverageExtensionTest : public UnitTest
{
    Q_OBJECT

private slots:
    void _claimsTheDisplayNameAndThePlanFileKey();
    void _exposesOnlyTheDisplayNameToThePatternMenu();
    void _refusesANameItDoesNotClaim();
    void _declaresNoCommandSetSoTheFirmwareDefaultStands();
    void _registersWithTheRegistryUnderBothNames();
    void _reofferingTheSameExtensionSucceedsSilently();
};
