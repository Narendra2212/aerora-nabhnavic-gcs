#pragma once

#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>

#include "AeroraMissionExtension.h"

/// \brief The mission extension that contributes the one Aerora complex item, Surface Coverage.
///
/// \section why Why an extension and not a branch in the plugin
///
/// `AeroraMissionExtension` exists so a product family's mission content is a new file rather than
/// a conditional inside shared mission code. This is the first implementation of it, and the item
/// it contributes is the one `DG-MIS` settles: coverage of a vertical or inclined surface, serving
/// painting, cleaning, facade inspection and structural fire fighting.
///
/// \section names Why two names are claimed for one item
///
/// `complexMissionItemNames()` returns both `canonicalName` and `jsonComplexItemTypeValue`, because
/// the registry dispatches on that list and two callers pass different names into it:
/// `MissionController::insertComplexMissionItem()` passes what the operator picked from the pattern
/// menu, and loading a saved plan passes `itemObject[jsonComplexItemTypeKey]`. Upstream matches both
/// per item. Claiming one name would either orphan every saved plan or put an internal identifier
/// in the menu. `operatorVisibleItemNames()` then narrows the menu back to the display name.
///
/// \section commands Which command set this declares, and which one it is not
///
/// `missionCommandSet()` returns the seven commands `DG-MIS.mission-command-set` settles, each an
/// existing upstream command of the common dialect with no Aerora identifier issued. That makes
/// `AeroraMissionExtensionRegistry::isMissionCommandSetDeclared()` true, which is what
/// `AERORA-MISSION-REQ-005` asks for: the set is stated rather than left to the empty default that
/// `FirmwarePlugin::supportedMissionCommands()` reads as "everything supported".
///
/// **This is the set this pattern uses, not the set the firmware supports, and the two must not be
/// confused.** The record gives each command a `missionNeed` and every one of them is a Surface
/// Coverage need: fly a pass, pass speed, actuate along a pass, engage an applicator, hold
/// attention on a point, station-keep. The record settles nothing about taking off, landing or
/// returning to launch, because this pattern does none of those.
///
/// So passing this list to `supportedMissionCommands()` would restrict the Plan view to seven
/// commands and remove `MAV_CMD_NAV_TAKEOFF`, `MAV_CMD_NAV_LAND` and
/// `MAV_CMD_NAV_RETURN_TO_LAUNCH` from it — an operator could not plan a return to launch. For
/// comparison, `APMFirmwarePlugin::supportedMissionCommands()` declares over thirty, plus
/// per-vehicle-class additions. Nothing in this build makes that mistake today because
/// `AeroraFirmwarePlugin` does not override the seam at all, and it must not start by handing it
/// this list.
///
/// \section emit Why none of the seven is emitted by the station
///
/// Every entry is recorded `stationMayEmit: false`. Each is written into a mission item and
/// executed by the flight controller; the station uploads the plan and originates none of them.
/// `DG-MIS-SOC-02` states the consequence directly: a station emitting `MAV_CMD_DO_SET_ACTUATOR`
/// would be the actuator path `DG-ROL` records as not permitted. Declaring a command here is
/// therefore a statement about what a plan may contain, never about what this station sends.
class AeroraSurfaceCoverageExtension : public AeroraMissionExtension
{
public:
    AeroraSurfaceCoverageExtension() = default;
    ~AeroraSurfaceCoverageExtension() override = default;

    AeroraSurfaceCoverageExtension(const AeroraSurfaceCoverageExtension&) = delete;
    AeroraSurfaceCoverageExtension& operator=(const AeroraSurfaceCoverageExtension&) = delete;

    [[nodiscard]] QString extensionId() const override;
    [[nodiscard]] QStringList complexMissionItemNames() const override;
    [[nodiscard]] QStringList operatorVisibleItemNames() const override;

    [[nodiscard]] ComplexMissionItem* createComplexMissionItem(const QString& canonicalName,
                                                               PlanMasterController* masterController,
                                                               bool flyView) override;

    [[nodiscard]] QList<MAV_CMD> missionCommandSet() const override;

    /// Opaque build identifier, not a protocol value and never transmitted.
    static constexpr const char* extensionIdValue = "aerora.mission.surface-coverage";
};
