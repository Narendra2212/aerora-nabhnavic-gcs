#pragma once

#include <QtQmlIntegration/QtQmlIntegration>

#include "SettingsGroup.h"

/// \brief The Aerora settings group: the retention caps `D-DAT-01` settles and the update interval `DG-FRS`
/// leaves to each deployment.
///
/// \section why Why the caps live here and not in the pruner
///
/// `D-DAT-01` was signed on 2026-11-05 as "operator-adjustable `SettingsFact`s in the Aerora
/// settings group, mirroring how `maxCacheDiskSize` drives tile pruning, with defaults of 365 days
/// of age and 2 GB of total size across `Events` and `EventValues`", raised or lowered per
/// deployment rather than compiled in. `AeroraStoreRetention` therefore takes an explicit cutoff or
/// cap from its caller and ships no default of its own (`P7-NOINV-002`); this group is the home the
/// decision names for the values, and the only place they are written down.
///
/// \section units Units are the caller's problem, deliberately
///
/// `eventRetentionDays` is an age and `AeroraStoreRetention::pruneEventsOlderThan()` takes an
/// absolute UTC-millisecond cutoff; `maxEventLogDiskSize` is in megabytes, mirroring
/// `maxCacheDiskSize`, and `pruneEventsToFitBytes()` takes bytes. Neither conversion happens here,
/// because a settings group that converted would own a clock and a unit policy it has no business
/// owning.
///
/// \section interval How often the aircraft reports
///
/// `systemUpdateInterval` is the interval in milliseconds at which the aircraft sends its payload and power
/// values. The accepted `DG-FRS` record calls a value old after ten of them and forbids compiling the
/// interval in, so the default is 0: not set, and no value is ever judged old.
///
/// \section limits Mission limits
///
/// `maxMissionHeight` and `maxMissionDistance` are the operator's own limits, in meters from home. The default is
/// 0: not set, and no mission is judged against them.
///
/// \section audit What this does not govern
///
/// Audit records. `D-DAT-02` settles that an audit record may never be deleted, by an operator or
/// by the pruner, and `AuditRecords` enforces it with `ON DELETE RESTRICT` where every other table
/// cascades. No setting here can reach one.
class AeroraSettings : public SettingsGroup
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")

public:
    AeroraSettings(QObject* parent = nullptr);

    DEFINE_SETTING_NAME_GROUP()

    DEFINE_SETTINGFACT(eventRetentionDays)
    DEFINE_SETTINGFACT(maxEventLogDiskSize)
    DEFINE_SETTINGFACT(systemUpdateInterval)
    DEFINE_SETTINGFACT(maxMissionHeight)
    DEFINE_SETTINGFACT(maxMissionDistance)
};
