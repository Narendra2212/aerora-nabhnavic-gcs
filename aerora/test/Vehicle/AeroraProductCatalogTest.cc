#include "AeroraProductCatalogTest.h"

#include <QtCore/QSettings>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

#include "AeroraProductCatalog.h"

namespace {

QStringList names(const AeroraProductCatalog& catalog)
{
    QStringList list;
    for (const QVariant& product : catalog.products()) {
        list.append(product.toMap().value(QStringLiteral("name")).toString());
    }
    return list;
}

void clearSavedProducts()
{
    QSettings().remove(QStringLiteral("AeroraProducts"));
}

}  // namespace

void AeroraProductCatalogTest::init()
{
    UnitTest::init();
    clearSavedProducts();
}

void AeroraProductCatalogTest::cleanup()
{
    clearSavedProducts();
    UnitTest::cleanup();
}

void AeroraProductCatalogTest::_shipsWithTheHexacopterAndTheOctocopter()
{
    const AeroraProductCatalog catalog;

    QCOMPARE(names(catalog), QStringList({QStringLiteral("Aerora Hexacopter"), QStringLiteral("Aerora Octocopter")}));
    QCOMPARE(catalog.airframes().size(), 4);
}

void AeroraProductCatalogTest::_anAddedProductIsKept()
{
    {
        AeroraProductCatalog catalog;
        QSignalSpy changed(&catalog, &AeroraProductCatalog::productsChanged);
        QCOMPARE(catalog.add(QStringLiteral("  Survey   Wing "), QStringLiteral("fixedWing"), false), QString());
        QCOMPARE(changed.count(), 1);
    }

    const AeroraProductCatalog reopened;
    QCOMPARE(reopened.products().size(), 3);
    const QVariantMap saved = reopened.products().constLast().toMap();
    QCOMPARE(saved.value(QStringLiteral("name")).toString(), QStringLiteral("Survey Wing"));
    QCOMPARE(saved.value(QStringLiteral("airframe")).toString(), QStringLiteral("fixedWing"));
    QCOMPARE(saved.value(QStringLiteral("tether")).toBool(), false);
    QCOMPARE(saved.value(QStringLiteral("builtIn")).toBool(), false);
}

void AeroraProductCatalogTest::_aProductThatCannotBeAddedSaysWhy()
{
    AeroraProductCatalog catalog;
    QSignalSpy changed(&catalog, &AeroraProductCatalog::productsChanged);

    QVERIFY(!catalog.add(QStringLiteral("   "), QStringLiteral("hexacopter"), true).isEmpty());
    QVERIFY(!catalog.add(QStringLiteral("aerora HEXACOPTER"), QStringLiteral("hexacopter"), true).isEmpty());
    QVERIFY(!catalog.add(QStringLiteral("Balloon"), QStringLiteral("balloon"), false).isEmpty());

    QCOMPARE(changed.count(), 0);
    QCOMPARE(catalog.products().size(), 2);
}

void AeroraProductCatalogTest::_onlyAddedProductsCanBeRemoved()
{
    AeroraProductCatalog catalog;
    QCOMPARE(catalog.add(QStringLiteral("Painter"), QStringLiteral("octocopter"), true), QString());

    catalog.remove(QStringLiteral("Aerora Hexacopter"));
    QCOMPARE(catalog.products().size(), 3);

    catalog.remove(QStringLiteral("Painter"));
    QCOMPARE(catalog.products().size(), 2);
    QCOMPARE(AeroraProductCatalog().products().size(), 2);
}

void AeroraProductCatalogTest::_anAircraftMatchesByAirframe()
{
    AeroraProductCatalog catalog;
    QCOMPARE(catalog.add(QStringLiteral("Battery Hexa"), QStringLiteral("hexacopter"), false), QString());

    QCOMPARE(catalog.matchingAirframe(QStringLiteral("hexacopter")),
             QStringList({QStringLiteral("Aerora Hexacopter"), QStringLiteral("Battery Hexa")}));
    QVERIFY(catalog.matchingAirframe(QStringLiteral("vtol")).isEmpty());

    // An aircraft whose airframe the station does not know must match nothing, not everything.
    QVERIFY(catalog.matchingAirframe(QString()).isEmpty());
    QVERIFY(catalog.matching(nullptr).isEmpty());
}

void AeroraProductCatalogTest::_reportedTypesMapToAirframes_data()
{
    QTest::addColumn<int>("vehicleType");
    QTest::addColumn<QString>("airframe");

    QTest::newRow("hexarotor") << static_cast<int>(MAV_TYPE_HEXAROTOR) << "hexacopter";
    QTest::newRow("octorotor") << static_cast<int>(MAV_TYPE_OCTOROTOR) << "octocopter";
    QTest::newRow("fixed wing") << static_cast<int>(MAV_TYPE_FIXED_WING) << "fixedWing";
    QTest::newRow("vtol") << static_cast<int>(MAV_TYPE_VTOL_FIXEDROTOR) << "vtol";
    QTest::newRow("quadrotor") << static_cast<int>(MAV_TYPE_QUADROTOR) << "";
    QTest::newRow("rover") << static_cast<int>(MAV_TYPE_GROUND_ROVER) << "";
}

void AeroraProductCatalogTest::_reportedTypesMapToAirframes()
{
    QFETCH(int, vehicleType);
    QFETCH(QString, airframe);

    QCOMPARE(AeroraProductCatalog::airframeFor(static_cast<MAV_TYPE>(vehicleType)), airframe);
}

void AeroraProductCatalogTest::_damagedSettingsAreSkipped()
{
    {
        QSettings settings;
        settings.beginWriteArray(QStringLiteral("AeroraProducts"));
        settings.setArrayIndex(0);
        settings.setValue(QStringLiteral("name"), QStringLiteral("Unknown Airframe"));
        settings.setValue(QStringLiteral("airframe"), QStringLiteral("zeppelin"));
        settings.setArrayIndex(1);
        settings.setValue(QStringLiteral("airframe"), QStringLiteral("hexacopter"));
        settings.setArrayIndex(2);
        settings.setValue(QStringLiteral("name"), QStringLiteral("Good"));
        settings.setValue(QStringLiteral("airframe"), QStringLiteral("vtol"));
        settings.endArray();
    }

    const AeroraProductCatalog catalog;
    QCOMPARE(catalog.products().size(), 3);
    QCOMPARE(names(catalog).constLast(), QStringLiteral("Good"));
}

UT_REGISTER_TEST(AeroraProductCatalogTest, TestLabel::Unit)
