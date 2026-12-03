#include "AeroraSurfaceObstructionTest.h"

#include <QtCore/QJsonObject>
#include <QtCore/QString>
#include <QtPositioning/QGeoCoordinate>
#include <QtTest/QTest>

#include "AeroraSurfaceObstruction.h"
#include "QGCMapPolygon.h"

namespace {

/// A small square, enough for QGCMapPolygon to consider itself valid.
void addSquare(QGCMapPolygon* polygon)
{
    polygon->appendVertex(QGeoCoordinate(47.1, 8.1, 0.0));
    polygon->appendVertex(QGeoCoordinate(47.1, 8.2, 0.0));
    polygon->appendVertex(QGeoCoordinate(47.2, 8.2, 0.0));
    polygon->appendVertex(QGeoCoordinate(47.2, 8.1, 0.0));
}

}  // namespace

void AeroraSurfaceObstructionTest::_metaDataResolvesFromTheResource()
{
    AeroraSurfaceObstruction obstruction;

    // Units come from the metadata resource. Empty means the JSON never reached :/json, which is a
    // wiring failure that is otherwise silent until an operator sees a unitless field.
    QCOMPARE(obstruction.height()->rawUnits(), QStringLiteral("vertical m"));
    QCOMPARE(obstruction.clearance()->rawUnits(), QStringLiteral("m"));

    QCOMPARE(obstruction.height()->name(), QStringLiteral("ObstructionHeight"));
    QCOMPARE(obstruction.clearance()->name(), QStringLiteral("ObstructionClearance"));
}

void AeroraSurfaceObstructionTest::_bothValuesStartAtZeroBecauseNoLimitIsSettled()
{
    AeroraSurfaceObstruction obstruction;

    QCOMPARE(obstruction.height()->rawValue().toDouble(), 0.0);
    QCOMPARE(obstruction.clearance()->rawValue().toDouble(), 0.0);
}

void AeroraSurfaceObstructionTest::_roundTripsThroughThePlanFormat()
{
    QJsonObject saved;
    {
        AeroraSurfaceObstruction source;
        source.height()->setRawValue(4.5);
        source.clearance()->setRawValue(1.25);
        addSquare(source.polygon());
        source.save(saved);
    }

    QVERIFY(saved.contains(QStringLiteral("ObstructionHeight")));
    QVERIFY(saved.contains(QStringLiteral("ObstructionClearance")));
    QVERIFY2(saved.contains(QString::fromLatin1(QGCMapPolygon::jsonPolygonKey)),
             "geometry must persist through the same polygon mechanism the plan format already uses");

    AeroraSurfaceObstruction loaded;
    QString errorString;
    QVERIFY2(loaded.load(saved, errorString), qPrintable(errorString));
    QVERIFY(errorString.isEmpty());

    QCOMPARE(loaded.height()->rawValue().toDouble(), 4.5);
    QCOMPARE(loaded.clearance()->rawValue().toDouble(), 1.25);
    QCOMPARE(loaded.polygon()->count(), 4);

    // A freshly loaded obstruction is not a pending edit.
    QVERIFY(!loaded.dirty());
}

void AeroraSurfaceObstructionTest::_aMalformedObstructionIsRefusedAndLeavesNoGeometry()
{
    // Height and clearance present, geometry absent: the shape a hand-edited or truncated plan
    // produces. Accepting it would hand an operator a standoff with no surface to stand off from.
    QJsonObject malformed;
    malformed[QStringLiteral("ObstructionHeight")] = 3.0;
    malformed[QStringLiteral("ObstructionClearance")] = 1.0;

    AeroraSurfaceObstruction obstruction;
    addSquare(obstruction.polygon());
    QCOMPARE(obstruction.polygon()->count(), 4);

    QString errorString;
    QVERIFY(!obstruction.load(malformed, errorString));
    QVERIFY2(!errorString.isEmpty(), "a refusal must say why");

    // Cleared rather than left holding the previous geometry, which would otherwise survive a
    // failed load and read as the obstruction the plan asked for.
    QCOMPARE(obstruction.polygon()->count(), 0);
}

void AeroraSurfaceObstructionTest::_editingAValueMarksItDirty()
{
    AeroraSurfaceObstruction obstruction;
    obstruction.setDirty(false);
    QVERIFY(!obstruction.dirty());

    obstruction.clearance()->setRawValue(2.0);
    QVERIFY2(obstruction.dirty(), "an edited clearance must mark the item dirty or the plan saves stale");
}

UT_REGISTER_TEST(AeroraSurfaceObstructionTest, TestLabel::Unit)
