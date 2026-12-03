#pragma once

#include "UnitTest.h"

/// \brief Asserts `AeroraSurfaceObstruction`: that its metadata resolves, that an obstruction
/// round-trips through the plan format, and that a malformed one is refused rather than
/// half-loaded.
///
/// \section metadata Why the metadata is asserted at all
///
/// The two facts are built from `:/json/AeroraSurfaceCoverage.SettingsGroup.json`, and nothing in
/// the build embeds that file unless the aggregation point is told to. If it is missing,
/// `FactMetaData::createMapFromJsonFile()` returns an empty map and every `SettingsFact` is
/// constructed from a null `FactMetaData` — a failure that shows up as a parameter with no units
/// in front of an operator, not as a compile error. Asserting the units here turns that into a
/// test failure.
///
/// \section zero Why zero is the expected default
///
/// `DG-MIS` settles the parameter set and settles that no limit on any parameter is settled. The
/// metadata therefore carries units and decimal places and no min, max or default, so both values
/// start at zero. A clearance of zero is not a usable standoff, and that is deliberate
/// (`P7-NOINV-002`): the limits are operating limits of the applicator working envelope and no
/// issued document supplies them yet.
class AeroraSurfaceObstructionTest : public UnitTest
{
    Q_OBJECT

private slots:
    void _metaDataResolvesFromTheResource();
    void _bothValuesStartAtZeroBecauseNoLimitIsSettled();
    void _roundTripsThroughThePlanFormat();
    void _aMalformedObstructionIsRefusedAndLeavesNoGeometry();
    void _editingAValueMarksItDirty();
};
