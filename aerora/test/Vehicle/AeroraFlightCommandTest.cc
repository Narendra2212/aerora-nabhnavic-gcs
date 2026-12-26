#include "AeroraFlightCommandTest.h"

#include <cmath>
#include <utility>

#include <QtCore/QRegularExpression>
#include <QtPositioning/QGeoCoordinate>
#include <QtTest/QTest>

#include "AeroraCommandAuthorizer.h"
#include "FirmwarePlugin.h"
#include "MAVLinkLib.h"
#include "Vehicle.h"
#include "VehicleSupports.h"

namespace {

class StubIdentityProvider : public AeroraIdentityProvider
{
public:
    [[nodiscard]] AeroraOperatorIdentity currentIdentity() const override
    {
        AeroraOperatorIdentity identity;
        identity.opaqueId = QStringLiteral("opaque-operator-1");
        identity.authenticated = true;
        return identity;
    }
};

class StubRoleResolver : public AeroraRoleResolver
{
public:
    [[nodiscard]] AeroraRoleAssignment resolve(const AeroraOperatorIdentity&) const override
    {
        AeroraRoleAssignment assignment;
        assignment.resolved = true;
        assignment.roleIds = QStringList{QStringLiteral("opaque-role-token")};
        return assignment;
    }
};

void clearChain()
{
    AeroraCommandAuthorizer* const authorizer = AeroraCommandAuthorizer::instance();
    authorizer->setIdentityProvider(nullptr);
    authorizer->setRoleResolver(nullptr);
    authorizer->setPolicy(nullptr);
    authorizer->setAuditSink(nullptr);
}

}  // namespace

class AeroraFlightCommandTest::RecordingPolicy : public AeroraAuthorizationPolicy
{
public:
    explicit RecordingPolicy(std::shared_ptr<Recorder> recorder)
        : _recorder(std::move(recorder))
    {}

    [[nodiscard]] bool isConfigured() const override { return true; }

    [[nodiscard]] AeroraAuthorizationDecision evaluate(const AeroraRoleAssignment&,
                                                       const AeroraGatedOperation& operation) const override
    {
        _recorder->commands.append(operation.command);

        AeroraAuthorizationDecision decision;
        decision.outcome =
            _recorder->allow ? AeroraAuthorizationOutcome::Allowed : AeroraAuthorizationOutcome::DeniedByPolicy;
        return decision;
    }

private:
    std::shared_ptr<Recorder> _recorder;
};

AeroraFlightCommandTest::AeroraFlightCommandTest(QObject* parent)
    : VehicleTest(parent)
{
    setAutopilotType(MAV_AUTOPILOT_GENERIC);
}

void AeroraFlightCommandTest::init()
{
    // The connect sequence runs without a policy, so only the commands under test are recorded.
    clearChain();
    VehicleTest::init();

    // Both are emitted while connecting, before a test body can expect them.
    ignoreLogMessage("Aerora.CorePlugin", QtWarningMsg,
                     QRegularExpression(QStringLiteral("allowing commands without authorization")));
    ignoreLogMessage("ComponentInformation.RequestMetaDataTypeStateMachine", QtWarningMsg,
                     QRegularExpression(QStringLiteral("failed to load metadata")));

    // The flying transition creates QGCPressure, which warns on hosts without a pressure backend.
    ignoreLogMessage("Utilities.QGCSensors", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Failed to connect to pressure backend")));
    ignoreLogMessage("Utilities.QGCSensors", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Error Initializing Pressure Sensor")));

    _recorder = std::make_shared<Recorder>();
    AeroraCommandAuthorizer* const authorizer = AeroraCommandAuthorizer::instance();
    authorizer->setIdentityProvider(std::make_unique<StubIdentityProvider>());
    authorizer->setRoleResolver(std::make_unique<StubRoleResolver>());
    authorizer->setPolicy(std::make_unique<RecordingPolicy>(_recorder));
}

void AeroraFlightCommandTest::cleanup()
{
    clearChain();
    VehicleTest::cleanup();
}

void AeroraFlightCommandTest::_arm()
{
    _mockLink->setArmed(true);
    QVERIFY_TRUE_WAIT(_vehicle->armed(), TestTimeout::mediumMs());
}

void AeroraFlightCommandTest::_fly()
{
    _arm();
    _vehicle->guidedModeTakeoff(10.0);
    QVERIFY_TRUE_WAIT(_vehicle->flying(), TestTimeout::mediumMs());
    QVERIFY_TRUE_WAIT(std::abs(_vehicle->altitudeRelative()->rawValue().toDouble() - 10.0) < 0.1,
                      TestTimeout::mediumMs());
}

void AeroraFlightCommandTest::_answer(int command, int result)
{
    _mockLink->sendUnexpectedCommandAck(static_cast<MAV_CMD>(command), static_cast<MAV_RESULT>(result));
}

QList<AeroraCommandSubject> AeroraFlightCommandTest::_sent(int command) const
{
    QList<AeroraCommandSubject> matching;
    for (const AeroraCommandSubject& subject : std::as_const(_recorder->commands)) {
        if (subject.mavCommand == command) {
            matching.append(subject);
        }
    }
    return matching;
}

void AeroraFlightCommandTest::_offersOnlyTheImplementedActions()
{
    const VehicleSupports* const supports = _vehicle->supports();
    QVERIFY(supports->guidedMode());
    QVERIFY(supports->pauseVehicle());
    QVERIFY(supports->guidedTakeoffWithAltitude());

    QVERIFY(!supports->takeoffMissionCommand());
    QVERIFY(!supports->orbitMode());
    QVERIFY(!supports->roiMode());
    QVERIFY(!supports->changeHeading());
    QVERIFY(!supports->smartRTL());
    QVERIFY(!_vehicle->firmwarePlugin()->isCapable(_vehicle, FirmwarePlugin::SetFlightModeCapability));
}

void AeroraFlightCommandTest::_takeoffNeedsAnArmedAircraft()
{
    QVERIFY(!_vehicle->armed());

    expectAppMessage(QRegularExpression(QStringLiteral("Arm the aircraft before taking off")));
    _vehicle->guidedModeTakeoff(10.0);
    verifyExpectedLogMessage();

    QVERIFY(_sent(MAV_CMD_NAV_TAKEOFF).isEmpty());
    QVERIFY(_sent(MAV_CMD_COMPONENT_ARM_DISARM).isEmpty());
}

void AeroraFlightCommandTest::_takeoffSendsAltitudeAboveHome()
{
    _arm();

    expectAppMessage(QRegularExpression(QStringLiteral("must be above the ground")));
    _vehicle->guidedModeTakeoff(0.0);
    verifyExpectedLogMessage();
    QVERIFY(_sent(MAV_CMD_NAV_TAKEOFF).isEmpty());

    _vehicle->guidedModeTakeoff(10.0);

    const QList<AeroraCommandSubject> sent = _sent(MAV_CMD_NAV_TAKEOFF);
    QCOMPARE(sent.count(), 1);
    QCOMPARE(sent.first().param7, 10.0f);
    QVERIFY(std::isnan(sent.first().param4));
    QVERIFY(std::isnan(sent.first().param5));
    QVERIFY(std::isnan(sent.first().param6));
    QVERIFY(_sent(MAV_CMD_COMPONENT_ARM_DISARM).isEmpty());
    QVERIFY_TRUE_WAIT(_vehicle->flying(), TestTimeout::mediumMs());
}

void AeroraFlightCommandTest::_landAndReturnSendStandardCommands()
{
    _fly();

    _vehicle->guidedModeRTL(false);
    _answer(MAV_CMD_NAV_RETURN_TO_LAUNCH, MAV_RESULT_ACCEPTED);
    QCOMPARE(_sent(MAV_CMD_NAV_RETURN_TO_LAUNCH).count(), 1);

    _vehicle->guidedModeLand();
    _answer(MAV_CMD_NAV_LAND, MAV_RESULT_ACCEPTED);
    const QList<AeroraCommandSubject> land = _sent(MAV_CMD_NAV_LAND);
    QCOMPARE(land.count(), 1);
    // Zero would be a real place on the map; "not specified" lands where the aircraft is.
    QVERIFY(std::isnan(land.first().param5));
    QVERIFY(std::isnan(land.first().param6));

    QVERIFY_TRUE_WAIT(_mockLink->receivedMavCommandCount(MAV_CMD_NAV_RETURN_TO_LAUNCH) == 1, TestTimeout::mediumMs());
    QVERIFY_TRUE_WAIT(_mockLink->receivedMavCommandCount(MAV_CMD_NAV_LAND) == 1, TestTimeout::mediumMs());
}

void AeroraFlightCommandTest::_refusalIsShownToTheOperator()
{
    _fly();

    expectAppMessage(QRegularExpression(QStringLiteral("Return To Launch.*denied")));
    _vehicle->guidedModeRTL(false);
    _answer(MAV_CMD_NAV_RETURN_TO_LAUNCH, MAV_RESULT_DENIED);
    verifyExpectedLogMessage();
}

void AeroraFlightCommandTest::_pauseHoldsThenChangesAltitudeOnceAccepted()
{
    _fly();

    _vehicle->guidedModeChangeAltitude(5.0, true /* pauseVehicle */);
    const QList<AeroraCommandSubject> pause = _sent(MAV_CMD_DO_PAUSE_CONTINUE);
    QCOMPARE(pause.count(), 1);
    QCOMPARE(pause.first().param1, 0.0f);
    QVERIFY(_sent(MAV_CMD_DO_CHANGE_ALTITUDE).isEmpty());

    _answer(MAV_CMD_DO_PAUSE_CONTINUE, MAV_RESULT_ACCEPTED);
    QCOMPARE(_sent(MAV_CMD_DO_CHANGE_ALTITUDE).count(), 1);
    _answer(MAV_CMD_DO_CHANGE_ALTITUDE, MAV_RESULT_ACCEPTED);
}

void AeroraFlightCommandTest::_pauseLeavesASmallAltitudeDifferenceAlone()
{
    _fly();

    _vehicle->guidedModeChangeAltitude(0.4, true /* pauseVehicle */);
    _answer(MAV_CMD_DO_PAUSE_CONTINUE, MAV_RESULT_ACCEPTED);

    QCOMPARE(_sent(MAV_CMD_DO_PAUSE_CONTINUE).count(), 1);
    QVERIFY(_sent(MAV_CMD_DO_CHANGE_ALTITUDE).isEmpty());
}

void AeroraFlightCommandTest::_refusedPauseDoesNotChangeAltitude()
{
    _fly();

    expectAppMessage(QRegularExpression(QStringLiteral("refused to pause")));
    _vehicle->guidedModeChangeAltitude(5.0, true /* pauseVehicle */);
    _answer(MAV_CMD_DO_PAUSE_CONTINUE, MAV_RESULT_DENIED);
    verifyExpectedLogMessage();

    QVERIFY(_sent(MAV_CMD_DO_CHANGE_ALTITUDE).isEmpty());
}

void AeroraFlightCommandTest::_changeAltitudeIsRelativeToHome()
{
    _fly();

    _vehicle->guidedModeChangeAltitude(5.0, false /* pauseVehicle */);
    _answer(MAV_CMD_DO_CHANGE_ALTITUDE, MAV_RESULT_ACCEPTED);

    const QList<AeroraCommandSubject> sent = _sent(MAV_CMD_DO_CHANGE_ALTITUDE);
    QCOMPARE(sent.count(), 1);
    QVERIFY(std::abs(sent.first().param1 - 15.0f) < 0.2f);
    QCOMPARE(sent.first().param2, static_cast<float>(MAV_FRAME_GLOBAL_RELATIVE_ALT));
}

void AeroraFlightCommandTest::_goToKeepsAltitudeAndFullPositionPrecision()
{
    _fly();
    QVERIFY(_vehicle->capabilityBits() & MAV_PROTOCOL_CAPABILITY_COMMAND_INT);

    const QGeoCoordinate target = _vehicle->coordinate().atDistanceAndAzimuth(50.0, 90.0);
    QVERIFY(_vehicle->guidedModeGotoLocation(target));
    _answer(MAV_CMD_DO_REPOSITION, MAV_RESULT_ACCEPTED);

    const QList<AeroraCommandSubject> sent = _sent(MAV_CMD_DO_REPOSITION);
    QCOMPARE(sent.count(), 1);
    QVERIFY(sent.first().commandInt);
    QCOMPARE(sent.first().param5, target.latitude());
    QCOMPARE(sent.first().param6, target.longitude());
    QVERIFY(std::abs(sent.first().param7 - 10.0f) < 0.2f);
}

void AeroraFlightCommandTest::_missionStartsOnTheGroundAndContinuesInFlight()
{
    expectAppMessage(QRegularExpression(QStringLiteral("Arm the aircraft before starting the mission")));
    _vehicle->startMission();
    verifyExpectedLogMessage();
    QVERIFY(_sent(MAV_CMD_MISSION_START).isEmpty());

    _arm();
    _vehicle->startMission();
    QCOMPARE(_sent(MAV_CMD_MISSION_START).count(), 1);
    QVERIFY(_sent(MAV_CMD_DO_PAUSE_CONTINUE).isEmpty());

    // Starting again in flight would send the aircraft back to the first item.
    _fly();
    _vehicle->startMission();
    _answer(MAV_CMD_DO_PAUSE_CONTINUE, MAV_RESULT_ACCEPTED);
    QCOMPARE(_sent(MAV_CMD_MISSION_START).count(), 1);
    QCOMPARE(_sent(MAV_CMD_DO_PAUSE_CONTINUE).count(), 1);
    QCOMPARE(_sent(MAV_CMD_DO_PAUSE_CONTINUE).first().param1, 1.0f);
}

void AeroraFlightCommandTest::_unauthorizedCommandIsNotSent()
{
    _arm();
    _recorder->allow = false;
    _mockLink->clearReceivedMavCommandCounts();

    expectLogMessage("Aerora.Authorization", QtWarningMsg, QRegularExpression(QStringLiteral("denied mavCommand")));
    expectLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Command not authorized, not queued")));
    expectAppMessage(QRegularExpression(QStringLiteral("Command not authorized")));
    _vehicle->guidedModeTakeoff(10.0);
    verifyExpectedLogMessage();
    verifyExpectedLogMessage();
    verifyExpectedLogMessage();

    // Refused before it could be queued, so there is nothing left that could still send it.
    QVERIFY(!_vehicle->isMavCommandPending(_vehicle->defaultComponentId(), MAV_CMD_NAV_TAKEOFF));
    QCOMPARE(_mockLink->receivedMavCommandCount(MAV_CMD_NAV_TAKEOFF), 0);
}

UT_REGISTER_TEST(AeroraFlightCommandTest, TestLabel::Integration, TestLabel::Vehicle)
