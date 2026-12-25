#pragma once

#include "BaseClasses/MissionTest.h"

class AeroraSurfaceCoverageComplexItem;
class SimpleMissionItem;

/// \brief Asserts that a Surface Coverage item refuses to become a mission when its path does not
/// keep the working distance, or when its path or a travel leg conflicts with an obstruction, and becomes
/// flyable again once the conflict is resolved.
class AeroraSurfaceCoverageComplexItemTest : public OfflineMissionTest
{
    Q_OBJECT

protected slots:
    void init() override;
    void cleanup() override;

private slots:
    void _pathIsRefusedUnlessItKeepsTheWorkingDistance_data();
    void _pathIsRefusedUnlessItKeepsTheWorkingDistance();
    void _pathIsRefusedOnlyInsideTheKeepOutVolume_data();
    void _pathIsRefusedOnlyInsideTheKeepOutVolume();
    void _editingTheItemReevaluatesTheRefusal();
    void _aLoadedPlanIsStillRefused();
    void _removingAnObstructionResetsTheEditedOne();
    void _travelLegIsRefusedOnlyInsideTheKeepOutVolume_data();
    void _travelLegIsRefusedOnlyInsideTheKeepOutVolume();
    void _travelLegThroughTheSurfaceIsRefused();
    void _returnToLaunchIsChecked();
    void _movingAnotherItemReevaluatesTheTravelLegs();

private:
    void _configure(AeroraSurfaceCoverageComplexItem* item) const;

    /// Launch, takeoff and a configured surface coverage item, returned in \a item.
    void _makePlan(const QGeoCoordinate& launch, double takeoffAltitude, AeroraSurfaceCoverageComplexItem*& item);
    SimpleMissionItem* _insertWaypoint(const QGeoCoordinate& coordinate, double altitude, int index);

    AeroraSurfaceCoverageComplexItem* _makeItem();

    /// Middle of the first flown leg, moved away from the surface by \a outwardMetres.
    QGeoCoordinate _besideFirstLeg(AeroraSurfaceCoverageComplexItem* item, double outwardMetres) const;

    void _setObstruction(AeroraSurfaceCoverageComplexItem* item, const QGeoCoordinate& center, double halfSize,
                         double height, double clearance) const;

    void _verifyRefused(AeroraSurfaceCoverageComplexItem* item, bool refused);
};
