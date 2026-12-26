#include "AeroraSurfaceCoverageComplexItemTest.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QObject>
#include <QtCore/QRegularExpression>
#include <QtPositioning/QGeoCoordinate>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

#include "AeroraMissionExtension.h"
#include "AeroraSurfaceCoverageComplexItem.h"
#include "AeroraSurfaceCoverageExtension.h"
#include "AeroraSurfaceObstruction.h"
#include "CoordFixtures.h"
#include "MissionController.h"
#include "MissionItem.h"
#include "SimpleMissionItem.h"

namespace {

constexpr double kSurfaceHalfSize = 20.0;

/// An axis-aligned square, clockwise from the north west.
QList<QGeoCoordinate> square(const QGeoCoordinate& center, double halfSize)
{
    const QGeoCoordinate north = center.atDistanceAndAzimuth(halfSize, 0.0);
    const QGeoCoordinate south = center.atDistanceAndAzimuth(halfSize, 180.0);
    return {north.atDistanceAndAzimuth(halfSize, 270.0), north.atDistanceAndAzimuth(halfSize, 90.0),
            south.atDistanceAndAzimuth(halfSize, 90.0), south.atDistanceAndAzimuth(halfSize, 270.0)};
}

/// A position in metres east and north of the middle of the surface.
QGeoCoordinate at(double east, double north)
{
    return TestFixtures::Coord::zurich().atDistanceAndAzimuth(east, 90.0).atDistanceAndAzimuth(north, 0.0);
}

}  // namespace

void AeroraSurfaceCoverageComplexItemTest::init()
{
    OfflineMissionTest::init();

    // AeroraCorePlugin registers this when the application starts, which a unit test never does.
    static AeroraSurfaceCoverageExtension extension;
    AeroraMissionExtensionRegistry::instance()->clear();
    QVERIFY(AeroraMissionExtensionRegistry::instance()->registerExtension(&extension));
}

void AeroraSurfaceCoverageComplexItemTest::cleanup()
{
    AeroraMissionExtensionRegistry::instance()->clear();
    OfflineMissionTest::cleanup();
}

AeroraSurfaceCoverageComplexItem* AeroraSurfaceCoverageComplexItemTest::_makeItem()
{
    // Owned by the plan controller, which the base class deletes.
    auto* const item = new AeroraSurfaceCoverageComplexItem(planController(), false /* flyView */);
    _configure(item);
    return item;
}

void AeroraSurfaceCoverageComplexItemTest::_configure(AeroraSurfaceCoverageComplexItem* item) const
{
    item->surfacePolygon()->setPath(square(TestFixtures::Coord::zurich(), kSurfaceHalfSize));
    item->workingDistance()->setRawValue(5.0);
    item->surfaceHeight()->setRawValue(10.0);
    item->passInterval()->setRawValue(5.0);
    item->startAltitude()->setRawValue(10.0);
    item->entryAltitude()->setRawValue(20.0);
}

void AeroraSurfaceCoverageComplexItemTest::_makePlan(const QGeoCoordinate& launch, double takeoffAltitude,
                                                     AeroraSurfaceCoverageComplexItem*& item)
{
    missionController()->setHomePosition(launch);
    auto* const takeoff = qobject_cast<SimpleMissionItem*>(missionController()->insertTakeoffItem(launch, 1));
    QVERIFY(takeoff);
    takeoff->altitude()->setRawValue(takeoffAltitude);

    item = qobject_cast<AeroraSurfaceCoverageComplexItem*>(missionController()->insertComplexMissionItem(
        QString::fromLatin1(AeroraSurfaceCoverageComplexItem::canonicalName), TestFixtures::Coord::zurich(), -1));
    QVERIFY(item);
    _configure(item);
}

SimpleMissionItem* AeroraSurfaceCoverageComplexItemTest::_insertWaypoint(const QGeoCoordinate& coordinate,
                                                                         double altitude, int index)
{
    auto* const waypoint =
        qobject_cast<SimpleMissionItem*>(missionController()->insertSimpleMissionItem(coordinate, index));
    if (waypoint) {
        waypoint->altitude()->setRawValue(altitude);
    }
    return waypoint;
}

QGeoCoordinate AeroraSurfaceCoverageComplexItemTest::_besideFirstLeg(AeroraSurfaceCoverageComplexItem* item,
                                                                     double outwardMetres) const
{
    const QGeoCoordinate start = item->flightPolygon()->vertexCoordinate(0);
    const QGeoCoordinate end = item->flightPolygon()->vertexCoordinate(1);
    const QGeoCoordinate middle = start.atDistanceAndAzimuth(start.distanceTo(end) / 2.0, start.azimuthTo(end));
    return middle.atDistanceAndAzimuth(outwardMetres, TestFixtures::Coord::zurich().azimuthTo(middle));
}

void AeroraSurfaceCoverageComplexItemTest::_setObstruction(AeroraSurfaceCoverageComplexItem* item,
                                                           const QGeoCoordinate& center, double halfSize, double height,
                                                           double clearance) const
{
    item->addObstruction();
    auto* const obstruction = item->obstructions()->value<AeroraSurfaceObstruction*>(item->obstructions()->count() - 1);
    obstruction->polygon()->setPath(square(center, halfSize));
    obstruction->height()->setRawValue(height);
    obstruction->clearance()->setRawValue(clearance);
}

void AeroraSurfaceCoverageComplexItemTest::_verifyRefused(AeroraSurfaceCoverageComplexItem* item, bool refused)
{
    QCOMPARE(!item->pathProblem().isEmpty(), refused);
    QCOMPARE(item->readyForSaveState(),
             refused ? VisualMissionItem::NotReadyForSaveData : VisualMissionItem::ReadyForSave);

    if (refused) {
        expectLogMessage("aerora.mission.surfacecoverage", QtWarningMsg,
                         QRegularExpression(QStringLiteral("no passes emitted")));
    }

    QObject itemParent;
    QList<MissionItem*> missionItems;
    item->appendMissionItems(missionItems, &itemParent);
    QCOMPARE(missionItems.isEmpty(), refused);

    if (refused) {
        verifyExpectedLogMessage();
    }
}

void AeroraSurfaceCoverageComplexItemTest::_pathIsRefusedUnlessItKeepsTheWorkingDistance_data()
{
    QTest::addColumn<QList<QGeoCoordinate>>("outline");
    QTest::addColumn<double>("workingDistance");
    QTest::addColumn<bool>("expectRefused");

    const QList<QGeoCoordinate> clockwise = square(TestFixtures::Coord::zurich(), kSurfaceHalfSize);
    const QList<QGeoCoordinate> counterClockwise(clockwise.crbegin(), clockwise.crend());

    // A 4 m wide notch in the north side.
    const QList<QGeoCoordinate> notched = {at(-20.0, 20.0), at(-2.0, 20.0), at(-2.0, 0.0),   at(2.0, 0.0),
                                           at(2.0, 20.0),   at(20.0, 20.0), at(20.0, -20.0), at(-20.0, -20.0)};

    QTest::newRow("not set") << clockwise << 0.0 << true;
    QTest::newRow("negative") << clockwise << -5.0 << true;
    QTest::newRow("just below the minimum") << clockwise << 0.99 << true;
    QTest::newRow("at the minimum") << clockwise << 1.0 << false;
    QTest::newRow("traced counter-clockwise") << counterClockwise << 5.0 << false;
    QTest::newRow("notch wide enough") << notched << 1.0 << false;
    QTest::newRow("notch too narrow") << notched << 5.0 << true;
}

void AeroraSurfaceCoverageComplexItemTest::_pathIsRefusedUnlessItKeepsTheWorkingDistance()
{
    QFETCH(QList<QGeoCoordinate>, outline);
    QFETCH(double, workingDistance);
    QFETCH(bool, expectRefused);

    AeroraSurfaceCoverageComplexItem* const item = _makeItem();
    item->surfacePolygon()->setPath(outline);
    item->workingDistance()->setRawValue(workingDistance);

    _verifyRefused(item, expectRefused);

    // An inward offset keeps the distance from the outline too, so the side is asserted separately.
    if (!expectRefused) {
        for (const QGeoCoordinate& vertex : item->flightPolygon()->coordinateList()) {
            QVERIFY(!item->surfacePolygon()->containsCoordinate(vertex));
        }
    }
}

void AeroraSurfaceCoverageComplexItemTest::_pathIsRefusedOnlyInsideTheKeepOutVolume_data()
{
    QTest::addColumn<bool>("atFirstVertex");
    QTest::addColumn<double>("outwardMetres");
    QTest::addColumn<double>("halfSize");
    QTest::addColumn<double>("height");
    QTest::addColumn<double>("clearance");
    QTest::addColumn<double>("entryAltitude");
    QTest::addColumn<bool>("expectRefused");

    // The first pass is at 10 m in every row.
    QTest::newRow("on the path") << false << 0.0 << 0.5 << 30.0 << 1.0 << 20.0 << true;
    QTest::newRow("path entirely inside it") << false << 0.0 << 200.0 << 30.0 << 1.0 << 20.0 << true;
    QTest::newRow("beside the path, within clearance") << false << 10.0 << 0.5 << 30.0 << 12.0 << 20.0 << true;
    QTest::newRow("beside the path, outside clearance") << false << 10.0 << 0.5 << 30.0 << 5.0 << 20.0 << false;
    QTest::newRow("below the path, within clearance") << false << 0.0 << 0.5 << 9.0 << 2.0 << 20.0 << true;
    QTest::newRow("below the path, outside clearance") << false << 0.0 << 0.5 << 5.0 << 2.0 << 20.0 << false;
    QTest::newRow("under the climb from a low entry") << true << 0.0 << 0.5 << 5.0 << 2.0 << 3.0 << true;
    QTest::newRow("low entry, obstruction elsewhere") << false << 0.0 << 0.5 << 5.0 << 2.0 << 3.0 << false;
    QTest::newRow("height not set") << false << 100.0 << 0.5 << 0.0 << 2.0 << 20.0 << true;
    QTest::newRow("clearance not set") << false << 100.0 << 0.5 << 5.0 << 0.0 << 20.0 << true;
}

void AeroraSurfaceCoverageComplexItemTest::_pathIsRefusedOnlyInsideTheKeepOutVolume()
{
    QFETCH(bool, atFirstVertex);
    QFETCH(double, outwardMetres);
    QFETCH(double, halfSize);
    QFETCH(double, height);
    QFETCH(double, clearance);
    QFETCH(double, entryAltitude);
    QFETCH(bool, expectRefused);

    AeroraSurfaceCoverageComplexItem* const item = _makeItem();
    item->entryAltitude()->setRawValue(entryAltitude);
    _verifyRefused(item, false);

    const QGeoCoordinate center =
        atFirstVertex ? item->flightPolygon()->vertexCoordinate(0) : _besideFirstLeg(item, outwardMetres);
    _setObstruction(item, center, halfSize, height, clearance);

    _verifyRefused(item, expectRefused);
}

void AeroraSurfaceCoverageComplexItemTest::_editingTheItemReevaluatesTheRefusal()
{
    AeroraSurfaceCoverageComplexItem* const item = _makeItem();
    item->setDirty(false);
    QSignalSpy readySpy(item, &VisualMissionItem::readyForSaveStateChanged);

    // An obstruction nobody has outlined yet blocks the plan rather than being ignored.
    item->addObstruction();
    QVERIFY(item->dirty());
    QVERIFY(readySpy.count() > 0);
    _verifyRefused(item, true);

    auto* const obstruction = item->obstructions()->value<AeroraSurfaceObstruction*>(0);
    obstruction->polygon()->setPath(square(_besideFirstLeg(item, 10.0), 0.5));
    obstruction->height()->setRawValue(30.0);
    item->setDirty(false);

    readySpy.clear();
    obstruction->clearance()->setRawValue(5.0);
    QVERIFY(item->dirty());
    QVERIFY(readySpy.count() > 0);
    _verifyRefused(item, false);

    // Moving the path into it is caught as well as moving it into the path.
    readySpy.clear();
    item->workingDistance()->setRawValue(15.0);
    QVERIFY(readySpy.count() > 0);
    _verifyRefused(item, true);

    readySpy.clear();
    item->startAltitude()->setRawValue(40.0);
    item->entryAltitude()->setRawValue(40.0);
    QVERIFY(readySpy.count() > 0);
    _verifyRefused(item, false);
}

void AeroraSurfaceCoverageComplexItemTest::_aLoadedPlanIsStillRefused()
{
    AeroraSurfaceCoverageComplexItem* const source = _makeItem();
    _setObstruction(source, _besideFirstLeg(source, 0.0), 0.5, 30.0, 1.0);
    QJsonArray saved;
    source->save(saved);
    QCOMPARE(saved.count(), 1);

    auto* const loaded = new AeroraSurfaceCoverageComplexItem(planController(), false /* flyView */);
    QString errorString;
    QVERIFY2(loaded->load(saved.first().toObject(), 1, errorString), qPrintable(errorString));

    QVERIFY(!loaded->dirty());
    _verifyRefused(loaded, true);
}

void AeroraSurfaceCoverageComplexItemTest::_removingAnObstructionResetsTheEditedOne()
{
    AeroraSurfaceCoverageComplexItem* const item = _makeItem();
    item->addObstruction();
    item->addObstruction();
    QCOMPARE(item->editedObstruction(), 1);

    // Otherwise the selection would slide onto whichever obstruction takes the freed index.
    item->setEditedObstruction(0);
    item->removeObstruction(0);
    QCOMPARE(item->editedObstruction(), -1);
    QCOMPARE(item->obstructions()->count(), 1);

    item->removeObstruction(5);
    QCOMPARE(item->obstructions()->count(), 1);

    item->removeObstruction(0);
    _verifyRefused(item, false);
}

void AeroraSurfaceCoverageComplexItemTest::_travelLegIsRefusedOnlyInsideTheKeepOutVolume_data()
{
    QTest::addColumn<QGeoCoordinate>("center");
    QTest::addColumn<double>("height");
    QTest::addColumn<double>("clearance");
    QTest::addColumn<double>("takeoffAltitude");
    QTest::addColumn<bool>("expectRefused");

    // Launch is 100 m west and 100 m north. The path is entered at the north west corner, at 20 m.
    QTest::newRow("across the leg") << at(-60.0, 60.0) << 30.0 << 4.0 << 20.0 << true;
    QTest::newRow("beside the leg, within clearance") << at(-60.0, 66.0) << 30.0 << 4.0 << 20.0 << true;
    QTest::newRow("beside the leg, outside clearance") << at(-60.0, 66.0) << 30.0 << 1.5 << 20.0 << false;
    QTest::newRow("below the leg, within clearance") << at(-60.0, 60.0) << 18.0 << 4.0 << 20.0 << true;
    QTest::newRow("below the leg, outside clearance") << at(-60.0, 60.0) << 10.0 << 4.0 << 20.0 << false;
    QTest::newRow("below only the high end of the leg") << at(-60.0, 60.0) << 25.0 << 4.0 << 60.0 << true;
    QTest::newRow("beside the climb at launch") << at(-103.0, 103.0) << 5.0 << 4.0 << 20.0 << true;
}

void AeroraSurfaceCoverageComplexItemTest::_travelLegIsRefusedOnlyInsideTheKeepOutVolume()
{
    QFETCH(QGeoCoordinate, center);
    QFETCH(double, height);
    QFETCH(double, clearance);
    QFETCH(double, takeoffAltitude);
    QFETCH(bool, expectRefused);

    AeroraSurfaceCoverageComplexItem* item = nullptr;
    _makePlan(at(-100.0, 100.0), takeoffAltitude, item);
    if (QTest::currentTestFailed()) {
        return;
    }
    _verifyRefused(item, false);

    _setObstruction(item, center, 1.0, height, clearance);
    _verifyRefused(item, expectRefused);
}

void AeroraSurfaceCoverageComplexItemTest::_travelLegThroughTheSurfaceIsRefused()
{
    // The path is entered at the north west corner, so a straight leg from the south east crosses the surface.
    AeroraSurfaceCoverageComplexItem* item = nullptr;
    _makePlan(at(100.0, -100.0), 40.0, item);
    if (QTest::currentTestFailed()) {
        return;
    }
    _verifyRefused(item, true);

    item->entryAltitude()->setRawValue(40.0);
    _verifyRefused(item, false);
}

void AeroraSurfaceCoverageComplexItemTest::_returnToLaunchIsChecked()
{
    AeroraSurfaceCoverageComplexItem* item = nullptr;
    _makePlan(at(-100.0, 100.0), 20.0, item);
    if (QTest::currentTestFailed()) {
        return;
    }
    QVERIFY(_insertWaypoint(at(0.0, 100.0), 20.0, -1));
    _setObstruction(item, at(-50.0, 100.0), 1.0, 30.0, 4.0);
    _verifyRefused(item, false);

    QVERIFY(missionController()->insertLandItem(at(-100.0, 100.0), -1));
    _verifyRefused(item, true);
}

void AeroraSurfaceCoverageComplexItemTest::_movingAnotherItemReevaluatesTheTravelLegs()
{
    AeroraSurfaceCoverageComplexItem* item = nullptr;
    _makePlan(at(-100.0, 100.0), 20.0, item);
    if (QTest::currentTestFailed()) {
        return;
    }
    _setObstruction(item, at(-60.0, 60.0), 1.0, 10.0, 4.0);
    SimpleMissionItem* const waypoint = _insertWaypoint(at(-60.0, 60.0), 20.0, 2);
    QVERIFY(waypoint);
    _verifyRefused(item, false);

    // Let the recalculation queued by building the plan finish, so only the edits below are counted.
    QTRY_COMPARE_WITH_TIMEOUT(missionController()->simpleFlightPathSegments()->count(), 3, TestTimeout::mediumMs());
    QCoreApplication::processEvents();

    QSignalSpy problemSpy(item, &AeroraSurfaceCoverageComplexItem::pathProblemChanged);
    waypoint->altitude()->setRawValue(5.0);
    QTRY_VERIFY_WITH_TIMEOUT(problemSpy.count() > 0, TestTimeout::mediumMs());
    _verifyRefused(item, true);

    problemSpy.clear();
    waypoint->setCoordinate(at(-100.0, 0.0));
    QTRY_VERIFY_WITH_TIMEOUT(problemSpy.count() > 0, TestTimeout::mediumMs());
    _verifyRefused(item, false);
}

UT_REGISTER_TEST(AeroraSurfaceCoverageComplexItemTest, TestLabel::Unit)
