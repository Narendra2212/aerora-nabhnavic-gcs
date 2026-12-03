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
/// \section commands Why no command set is declared
///
/// `missionCommandSet()` returns empty, and the registry reads that as "declares none" rather than
/// "all". `DG-MIS` settles that the item needs no Aerora command identifier — every command is an
/// existing upstream one — so there is no Aerora set to declare, and
/// `FirmwarePlugin::supportedMissionCommands()` treats an empty list as "everything supported",
/// which `AERORA-MISSION-REQ-005` forbids relying on. Leaving it empty keeps
/// `isMissionCommandSetDeclared()` false and upstream's behaviour in place, which is the honest
/// state rather than a guessed list.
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
