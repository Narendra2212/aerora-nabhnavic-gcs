#include "AeroraSurfaceCoverageUITest.h"

#include <QtCore/QRegularExpression>
#include <QtPositioning/QGeoCoordinate>
#include <QtQuick/QQuickItem>
#include <QtTest/QTest>

#include "AeroraSurfaceCoverageComplexItem.h"
#include "MissionController.h"

UT_REGISTER_TEST(AeroraSurfaceCoverageUITest, TestLabel::Integration, TestLabel::MissionManager)

void AeroraSurfaceCoverageUITest::init()
{
    QmlUITestBase::init();

    // Emitted once per process by AeroraCorePlugin, so only whichever test runs first observes them.
    ignoreLogMessage("Aerora.CorePlugin", QtWarningMsg,
                     QRegularExpression(QStringLiteral("no platform key protector available")));
    ignoreLogMessage("Aerora.CorePlugin", QtWarningMsg,
                     QRegularExpression(QStringLiteral("command authorization is NOT being enforced")));
}

void AeroraSurfaceCoverageUITest::_surfaceAndObstructionsAreEditableOnThePlanMap()
{
    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    QVERIFY(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewPlan")));
    QQuickItem* const planView = findVisibleItem(_rootItem, QStringLiteral("mainView_plan"), TestTimeout::mediumMs());
    QVERIFY(planView);
    auto* const missionController =
        qobject_cast<MissionController*>(planView->property("_missionController").value<QObject*>());
    QVERIFY(missionController);

    const QGeoCoordinate center(47.397742, 8.545594);
    missionController->setHomePosition(center);
    auto* const item = qobject_cast<AeroraSurfaceCoverageComplexItem*>(missionController->insertComplexMissionItem(
        QString::fromLatin1(AeroraSurfaceCoverageComplexItem::canonicalName), center, -1, true /* makeCurrentItem */));
    QVERIFY(item);

    const auto isEditable = [this](const char* objectName) {
        const QQuickItem* const visual = findItem(_rootItem, QString::fromLatin1(objectName));
        return visual && visual->property("interactive").toBool();
    };

    QVERIFY_TRUE_WAIT(isEditable("aeroraSurfaceOutlineVisual"), TestTimeout::mediumMs());
    QVERIFY(!findItem(_rootItem, QStringLiteral("aeroraObstructionVisual")));
    QVERIFY_TRUE_WAIT(findItem(_rootItem, QStringLiteral("surfaceCoverageAddObstruction")) != nullptr,
                      TestTimeout::mediumMs());

    // Exactly one outline is editable at a time: both would put two polygon toolbars on top of each other.
    item->addObstruction();
    QVERIFY_TRUE_WAIT(isEditable("aeroraObstructionVisual"), TestTimeout::mediumMs());
    QVERIFY(!isEditable("aeroraSurfaceOutlineVisual"));

    const QQuickItem* const problem = findItem(_rootItem, QStringLiteral("surfaceCoverageObstructionProblem"));
    QVERIFY(problem);
    QCOMPARE(problem->property("text").toString(), item->obstructionProblem());
    QVERIFY(!item->obstructionProblem().isEmpty());

    item->removeObstruction(0);
    QVERIFY_TRUE_WAIT(!findItem(_rootItem, QStringLiteral("aeroraObstructionVisual")), TestTimeout::mediumMs());
    QVERIFY(isEditable("aeroraSurfaceOutlineVisual"));
}
