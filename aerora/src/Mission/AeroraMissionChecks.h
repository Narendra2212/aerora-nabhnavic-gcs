#pragma once

#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QVariantList>
#include <QtPositioning/QGeoCoordinate>
#include <QtQmlIntegration/QtQmlIntegration>

#include "AeroraMissionValidationReport.h"

class AeroraMissionObserver;
class AeroraMissionSnapshot;

/// Runs AeroraMissionValidator over the station's plan and the aircraft's mission, and words the result for
/// the operator.
///
/// It only reports. Nothing here blocks an upload or a flight, and nothing here sends anything to the aircraft.
///
/// The plan is measured from its own planned home, which is its first item. The aircraft's mission is measured
/// from the home position the aircraft reports.
class AeroraMissionChecks : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Attached to a vehicle by the Aerora firmware plugin")

    /// Each entry is a map of `label`, `status`, `problem` and `checked`, in AeroraMissionCheck::CheckId order.
    Q_PROPERTY(QVariantList planChecks READ planChecks NOTIFY checksChanged)
    Q_PROPERTY(QVariantList vehicleChecks READ vehicleChecks NOTIFY checksChanged)
    /// The height and distance entries of vehicleChecks alone, for the flight overlay.
    Q_PROPERTY(QVariantList vehicleLimits READ vehicleLimits NOTIFY checksChanged)

public:
    static constexpr const char* kServiceName = "missionChecks";

    /// @param firmwareTakesHomeItem `FirmwarePlugin::sendHomePositionToVehicle()`. When false the aircraft's
    ///        item numbers are one lower than the plan's.
    AeroraMissionChecks(AeroraMissionObserver* observer, bool firmwareTakesHomeItem, QObject* parent = nullptr);

    [[nodiscard]] const AeroraMissionValidationReport& planReport() const { return _planReport; }

    [[nodiscard]] const AeroraMissionValidationReport& vehicleReport() const { return _vehicleReport; }

    [[nodiscard]] QVariantList planChecks() const;
    [[nodiscard]] QVariantList vehicleChecks() const;
    [[nodiscard]] QVariantList vehicleLimits() const;

    /// Limits in meters. Zero means not set.
    void setMaximumHeight(double meters);
    void setMaximumDistance(double meters);

    void setVehicleHome(const QGeoCoordinate& home);

signals:
    void checksChanged();

    /// The aircraft's mission has just been found to break a limit. @a problems is worded for the operator.
    void vehicleMissionOverLimit(const QString& problems);

private:
    void _planChanged();
    void _vehicleMissionChanged();
    void _recheckPlan();
    void _recheckVehicle();
    void _announceIfOverLimit();

    [[nodiscard]] AeroraMissionValidationReport _validate(const AeroraMissionSnapshot& mission,
                                                          const QGeoCoordinate& home) const;
    [[nodiscard]] static QStringList _limitProblems(const AeroraMissionValidationReport& report, int itemNumberOffset);
    [[nodiscard]] static QVariantMap _entry(const AeroraMissionCheck& check, int itemNumberOffset);

    QPointer<AeroraMissionObserver> _observer;
    const int _vehicleItemNumberOffset;
    const bool _firmwareTakesHomeItem;
    double _maximumHeightMeters = 0.0;
    double _maximumDistanceMeters = 0.0;
    QGeoCoordinate _vehicleHome;
    AeroraMissionValidationReport _planReport;
    AeroraMissionValidationReport _vehicleReport;
    bool _overLimitAnnounced = false;
};
