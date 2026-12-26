#pragma once

#include "UnitTest.h"

/// \brief Asserts `AeroraSettings`: that the group reaches `SettingsManager` under the one accessor
/// name the generated pages resolve, and that it carries the `D-DAT-01` retention caps as signed.
///
/// \section why Why the accessor name is asserted rather than trusted
///
/// `SettingsManager::registerCustomSettingsGroup()` takes ownership and **deletes a group whose
/// accessor name it rejects**, so a typo removes the retention caps with a warning and no failure
/// at the point of the mistake. The name is also a derivation rather than a free choice: it must be
/// the camelCase stem of `Aerora.SettingsGroup.json` plus `Settings`. Asserting it here means
/// renaming the JSON without renaming the accessor fails a test instead of silently shipping a
/// station whose retention settings do not exist.
///
/// \section defaults Why the default values are asserted
///
/// 365 days and 2 GB are not implementation choices. They were signed by Product on 2026-11-05 in
/// `closures/DG-STO.retention.json` under `D-DAT-01`, and `AeroraStoreRetention` deliberately ships
/// no default of its own (`P7-NOINV-002`), so this group is the only place they exist. A silent edit
/// to either would change a signed decision, which is what these assertions exist to catch.
class AeroraSettingsTest : public UnitTest
{
    Q_OBJECT

private slots:
    void _groupIsRegisteredUnderTheDerivedAccessorName();
    void _accessorNameSatisfiesTheQmlIdentifierRule();
    void _eventRetentionDaysCarriesTheSignedDefault();
    void _maxEventLogDiskSizeCarriesTheSignedDefault();
    void _retentionFactsCarryTheUnitsTheCallersConvertFrom();
    void _updateIntervalIsNotSetByDefault();
    void _missionLimitsAreNotSetByDefault();
    void _theGeneratedPageIsInResources();
    void _theGeneratedPageIsReachableFromThePagesModel();
};
