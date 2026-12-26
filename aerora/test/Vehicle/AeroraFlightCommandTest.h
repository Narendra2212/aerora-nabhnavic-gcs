#pragma once

#include <memory>

#include <QtCore/QList>

#include "AeroraAuthorization.h"
#include "BaseClasses/VehicleTest.h"

/// The flight commands a connected Aerora multirotor is sent, and what the operator is told when one is not obeyed.
///
/// Commands are read where the authorization gate evaluates them, which is the last point before the link and
/// carries every parameter. MockLink's counters show whether a command reached the aircraft.
class AeroraFlightCommandTest : public VehicleTest
{
    Q_OBJECT

public:
    explicit AeroraFlightCommandTest(QObject* parent = nullptr);

protected slots:
    void init() override;
    void cleanup() override;

private slots:
    void _offersOnlyTheImplementedActions();
    void _takeoffNeedsAnArmedAircraft();
    void _takeoffSendsAltitudeAboveHome();
    void _landAndReturnSendStandardCommands();
    void _refusalIsShownToTheOperator();
    void _pauseHoldsThenChangesAltitudeOnceAccepted();
    void _pauseLeavesASmallAltitudeDifferenceAlone();
    void _refusedPauseDoesNotChangeAltitude();
    void _changeAltitudeIsRelativeToHome();
    void _goToKeepsAltitudeAndFullPositionPrecision();
    void _missionStartsOnTheGroundAndContinuesInFlight();
    void _unauthorizedCommandIsNotSent();

private:
    struct Recorder
    {
        QList<AeroraCommandSubject> commands;
        bool allow = true;
    };

    class RecordingPolicy;

    void _arm();
    void _fly();
    /// Answers @a command before MockLink's own reply to it is processed.
    void _answer(int command, int result);
    QList<AeroraCommandSubject> _sent(int command) const;

    std::shared_ptr<Recorder> _recorder;
};
