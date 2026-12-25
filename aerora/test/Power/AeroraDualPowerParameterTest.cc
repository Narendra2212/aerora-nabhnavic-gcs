#include "AeroraDualPowerParameterTest.h"

#include <QtCore/QRegularExpression>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

#include "AeroraDualPowerConfiguration.h"
#include "ParameterManager.h"
#include "Vehicle.h"

UT_REGISTER_TEST(AeroraDualPowerParameterTest, TestLabel::Integration, TestLabel::Vehicle)

void AeroraDualPowerParameterTest::init()
{
    VehicleTest::init();

    // Latched once per process and emitted by the connect above, so it cannot be expected here.
    ignoreLogMessage("Aerora.CorePlugin", QtWarningMsg,
                     QRegularExpression(QStringLiteral("allowing commands without authorization")));
}

void AeroraDualPowerParameterTest::_reportParameter(const char* name, float value)
{
    mavlink_message_t message{};
    (void) mavlink_msg_param_value_pack(static_cast<uint8_t>(vehicle()->id()),
                                        static_cast<uint8_t>(vehicle()->defaultComponentId()), &message, name, value,
                                        MAV_PARAM_TYPE_REAL32, 1 /* param_count */, UINT16_MAX /* param_index */);
    vehicle()->parameterManager()->mavlinkMessageReceived(message);
}

void AeroraDualPowerParameterTest::_aValueReportedAfterTheInitialLoadIsFollowed_data()
{
    QTest::addColumn<bool>("parametersExistFirst");

    QTest::newRow("parameters first reported after construction") << false;
    QTest::newRow("parameters already present at construction") << true;
}

void AeroraDualPowerParameterTest::_aValueReportedAfterTheInitialLoadIsFollowed()
{
    QFETCH(bool, parametersExistFirst);

    const auto reportBatteryOperation = [this]() {
        _reportParameter(AeroraDualPowerConfiguration::kTetheredPowerParameter, 0.0F);
        _reportParameter(AeroraDualPowerConfiguration::kTetherFenceModeParameter, 0.0F);
        _reportParameter(AeroraDualPowerConfiguration::kTetherFenceRadiusParameter, 30.0F);
    };

    if (parametersExistFirst) {
        reportBatteryOperation();
    }
    AeroraDualPowerConfiguration configuration(vehicle());
    if (!parametersExistFirst) {
        QVERIFY(!configuration.isPowerSourceKnown());
        reportBatteryOperation();
    }

    QVERIFY(configuration.isPowerSourceKnown());
    QVERIFY(!configuration.isTetherPowerConfigured());
    QVERIFY(configuration.isInterlockConsistent());
    QVERIFY(!configuration.isReserveCapacityUnknown());
    QCOMPARE(configuration.tetherFenceRadiusMetres(), 30.0F);

    // The switch that used to stay invisible until reconnect: tether power, fence not yet matching.
    QSignalSpy changedSpy(&configuration, &AeroraDualPowerConfiguration::configurationChanged);
    expectLogMessage("aerora.power.dualpower", QtWarningMsg,
                     QRegularExpression(QStringLiteral("tether interlock inconsistent")));
    _reportParameter(AeroraDualPowerConfiguration::kTetheredPowerParameter, 1.0F);
    verifyExpectedLogMessage();

    QCOMPARE(changedSpy.count(), 1);
    QVERIFY(configuration.isTetherPowerConfigured());
    QVERIFY(!configuration.isInterlockConsistent());
    QVERIFY(configuration.isReserveCapacityUnknown());

    _reportParameter(AeroraDualPowerConfiguration::kTetherFenceModeParameter, 1.0F);
    QVERIFY(configuration.isInterlockConsistent());

    _reportParameter(AeroraDualPowerConfiguration::kTetherFenceRadiusParameter, 45.0F);
    QCOMPARE(configuration.tetherFenceRadiusMetres(), 45.0F);
}
