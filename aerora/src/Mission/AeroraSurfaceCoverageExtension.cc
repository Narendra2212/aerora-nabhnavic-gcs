#include "AeroraSurfaceCoverageExtension.h"

#include "AeroraSurfaceCoverageComplexItem.h"

QString AeroraSurfaceCoverageExtension::extensionId() const
{
    return QString::fromLatin1(extensionIdValue);
}

QStringList AeroraSurfaceCoverageExtension::complexMissionItemNames() const
{
    // Both names, because this list is the registry's dispatch set and the two callers that reach
    // it pass different ones: the pattern menu passes the display name, a loading plan passes the
    // plan-file key. See the class comment.
    return {QString::fromLatin1(AeroraSurfaceCoverageComplexItem::canonicalName),
            QString::fromLatin1(AeroraSurfaceCoverageComplexItem::jsonComplexItemTypeValue)};
}

QStringList AeroraSurfaceCoverageExtension::operatorVisibleItemNames() const
{
    // Only the display name. The plan-file key is an internal identifier and has no business in a
    // menu an operator reads.
    return {QString::fromLatin1(AeroraSurfaceCoverageComplexItem::canonicalName)};
}

ComplexMissionItem* AeroraSurfaceCoverageExtension::createComplexMissionItem(const QString& canonicalName,
                                                                             PlanMasterController* masterController,
                                                                             bool flyView)
{
    // Returning nullptr for a name this extension does not claim is required rather than optional:
    // the registry relies on it to keep one extension from answering for another.
    if (!complexMissionItemNames().contains(canonicalName)) {
        return nullptr;
    }

    return new AeroraSurfaceCoverageComplexItem(masterController, flyView);
}

QList<MAV_CMD> AeroraSurfaceCoverageExtension::missionCommandSet() const
{
    // Empty means "declares no set", which the registry distinguishes from "all commands".
    // DG-MIS settles that every command this item needs is an existing upstream one and no Aerora
    // identifier is issued, so there is no Aerora set to declare. Returning a guessed list here
    // would reach FirmwarePlugin::supportedMissionCommands(), which AERORA-MISSION-REQ-005 forbids.
    return {};
}
