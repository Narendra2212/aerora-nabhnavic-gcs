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
    // The seven commands DG-MIS.mission-command-set settles, in the order that record lists them,
    // each an existing upstream command of the common dialect with no Aerora identifier issued.
    //
    // Transcribed from the signed record rather than chosen here. The trailing comment on each is
    // the missionNeed the record states, so a reader can check this list against it without
    // opening the record, and a command appearing here without a need is visibly wrong.
    return {
        MAV_CMD_NAV_WAYPOINT,            // Fly a pass
        MAV_CMD_DO_CHANGE_SPEED,         // Pass speed
        MAV_CMD_DO_SET_CAM_TRIGG_DIST,   // Actuate at a fixed interval along a pass
        MAV_CMD_DO_SET_ACTUATOR,         // Discrete applicator engage and release
        MAV_CMD_DO_SET_SERVO,            // The same, where the applicator is a servo channel
        MAV_CMD_DO_SET_ROI_LOCATION,     // Hold attention on a point
        MAV_CMD_NAV_LOITER_TIME,         // Station-keeping at a point
    };
}
