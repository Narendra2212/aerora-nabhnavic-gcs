#include "AeroraMissionChecks.h"

#include <QtCore/QStringList>
#include <QtCore/QVariantMap>

#include "AeroraMissionObserver.h"
#include "AeroraMissionValidator.h"
#include "FactMetaData.h"

namespace {

bool isLimit(AeroraMissionCheck::CheckId id)
{
    return (id == AeroraMissionCheck::MaximumHeight) || (id == AeroraMissionCheck::MaximumDistance);
}

QString lengthText(AeroraMissionCheck::CheckId id, double meters)
{
    const bool vertical = (id == AeroraMissionCheck::MaximumHeight);
    const QVariant value = vertical ? FactMetaData::metersToAppSettingsVerticalDistanceUnits(meters)
                                    : FactMetaData::metersToAppSettingsHorizontalDistanceUnits(meters);
    const QString units = vertical ? FactMetaData::appSettingsVerticalDistanceUnitsString()
                                   : FactMetaData::appSettingsHorizontalDistanceUnitsString();
    return QStringLiteral("%1 %2").arg(value.toDouble(), 0, 'f', 1).arg(units);
}

QString labelFor(AeroraMissionCheck::CheckId id)
{
    switch (id) {
        case AeroraMissionCheck::MissionPresence:
            return AeroraMissionChecks::tr("Has items to fly");
        case AeroraMissionCheck::SequenceNumbering:
            return AeroraMissionChecks::tr("Items in order");
        case AeroraMissionCheck::FrameValidity:
            return AeroraMissionChecks::tr("Item types readable");
        case AeroraMissionCheck::CoordinateRange:
            return AeroraMissionChecks::tr("Positions valid");
        case AeroraMissionCheck::ResumeCompatibility:
            return AeroraMissionChecks::tr("Can be resumed");
        case AeroraMissionCheck::ResumeStateCarryForward:
            return AeroraMissionChecks::tr("Settings kept on resume");
        case AeroraMissionCheck::MissionCommandSupport:
            return AeroraMissionChecks::tr("Commands supported");
        case AeroraMissionCheck::VehicleCapabilityAgreement:
            return AeroraMissionChecks::tr("Aircraft can do it");
        case AeroraMissionCheck::GeometryLimits:
            return AeroraMissionChecks::tr("Spacing and turns");
        case AeroraMissionCheck::MaximumHeight:
            return AeroraMissionChecks::tr("Height limit");
        case AeroraMissionCheck::MaximumDistance:
            return AeroraMissionChecks::tr("Distance limit");
    }

    return AeroraMissionCheck::checkIdToString(id);
}

QString reasonText(const AeroraMissionCheck& check)
{
    switch (check.unavailableReason()) {
        case AeroraMissionCheck::NothingMissing:
            break;
        case AeroraMissionCheck::MissionNotCaptured:
            return AeroraMissionChecks::tr("Not checked: no mission yet");
        case AeroraMissionCheck::MissionEmpty:
            return AeroraMissionChecks::tr("Not checked: the mission is empty");
        case AeroraMissionCheck::NoApplicableItems:
            return AeroraMissionChecks::tr("Not checked: no item applies");
        case AeroraMissionCheck::NoDeclaredMissionCommandSet:
            return AeroraMissionChecks::tr("Not checked: no command list for this aircraft");
        case AeroraMissionCheck::NoReportedCapability:
            return AeroraMissionChecks::tr("Not checked: the aircraft has not said what it can do");
        case AeroraMissionCheck::NoApprovedOperatingLimits:
            return isLimit(check.id()) ? AeroraMissionChecks::tr("Not set")
                                       : AeroraMissionChecks::tr("Not checked: no limit exists for this");
        case AeroraMissionCheck::NoResumeIndexSupplied:
            return AeroraMissionChecks::tr("Not checked: nothing to resume");
        case AeroraMissionCheck::NoHomePosition:
            return AeroraMissionChecks::tr("Not checked: home position unknown");
        case AeroraMissionCheck::PositionNotComparable:
            return AeroraMissionChecks::tr("Not checked: an item can't be measured from home");
    }

    return AeroraMissionChecks::tr("Not checked");
}

QString statusFor(const AeroraMissionCheck& check, int itemNumberOffset)
{
    const int itemNumber = check.measuredItem() + itemNumberOffset;

    switch (check.outcome()) {
        case AeroraMissionCheck::NotPerformed:
            return reasonText(check);
        case AeroraMissionCheck::Passed:
            return isLimit(check.id())
                       ? AeroraMissionChecks::tr("OK, at most %1").arg(lengthText(check.id(), check.measuredMeters()))
                       : AeroraMissionChecks::tr("OK");
        case AeroraMissionCheck::Failed:
            return isLimit(check.id()) ? AeroraMissionChecks::tr("Over: plan item %1 is at %2")
                                             .arg(itemNumber)
                                             .arg(lengthText(check.id(), check.measuredMeters()))
                                       : AeroraMissionChecks::tr("Problem found");
    }

    return AeroraMissionChecks::tr("Not checked");
}

}  // namespace

AeroraMissionChecks::AeroraMissionChecks(AeroraMissionObserver* observer, bool firmwareTakesHomeItem, QObject* parent)
    : QObject(parent)
    , _observer(observer)
    , _vehicleItemNumberOffset(firmwareTakesHomeItem ? 0 : 1)
    , _firmwareTakesHomeItem(firmwareTakesHomeItem)
{
    if (_observer) {
        (void) connect(_observer, &AeroraMissionObserver::gcsPlanChanged, this, &AeroraMissionChecks::_planChanged);
        (void) connect(_observer, &AeroraMissionObserver::vehicleMissionChanged, this,
                       &AeroraMissionChecks::_vehicleMissionChanged);
    }

    _recheckPlan();
    _recheckVehicle();
}

QVariantList AeroraMissionChecks::planChecks() const
{
    QVariantList entries;
    for (const AeroraMissionCheck& check : _planReport.checks()) {
        entries.append(_entry(check, 0));
    }
    return entries;
}

QVariantList AeroraMissionChecks::vehicleChecks() const
{
    QVariantList entries;
    for (const AeroraMissionCheck& check : _vehicleReport.checks()) {
        entries.append(_entry(check, _vehicleItemNumberOffset));
    }
    return entries;
}

QVariantList AeroraMissionChecks::vehicleLimits() const
{
    QVariantList entries;
    for (const AeroraMissionCheck& check : _vehicleReport.checks()) {
        if (isLimit(check.id())) {
            entries.append(_entry(check, _vehicleItemNumberOffset));
        }
    }
    return entries;
}

void AeroraMissionChecks::setMaximumHeight(double meters)
{
    _maximumHeightMeters = meters;
    _recheckPlan();
    _recheckVehicle();
    emit checksChanged();
    _announceIfOverLimit();
}

void AeroraMissionChecks::setMaximumDistance(double meters)
{
    _maximumDistanceMeters = meters;
    _recheckPlan();
    _recheckVehicle();
    emit checksChanged();
    _announceIfOverLimit();
}

void AeroraMissionChecks::setVehicleHome(const QGeoCoordinate& home)
{
    _vehicleHome = home;
    _recheckVehicle();
    emit checksChanged();
    _announceIfOverLimit();
}

void AeroraMissionChecks::_planChanged()
{
    _recheckPlan();
    emit checksChanged();
}

void AeroraMissionChecks::_vehicleMissionChanged()
{
    // A new mission is announced again even if the one before it was over a limit too.
    _overLimitAnnounced = false;
    _recheckVehicle();
    emit checksChanged();
    _announceIfOverLimit();
}

void AeroraMissionChecks::_recheckPlan()
{
    const AeroraMissionSnapshot plan = _observer ? _observer->gcsPlan() : AeroraMissionSnapshot();

    QGeoCoordinate home;
    if (plan.itemCount() > 0) {
        const AeroraMissionItemFingerprint& homeItem = plan.items().constFirst();
        home = QGeoCoordinate(homeItem.param5, homeItem.param6, homeItem.param7);
    }

    _planReport = _validate(plan, home);
}

void AeroraMissionChecks::_recheckVehicle()
{
    _vehicleReport = _validate(_observer ? _observer->vehicleMission() : AeroraMissionSnapshot(), _vehicleHome);
}

void AeroraMissionChecks::_announceIfOverLimit()
{
    const QStringList problems = _limitProblems(_vehicleReport, _vehicleItemNumberOffset);
    if (problems.isEmpty()) {
        _overLimitAnnounced = false;
        return;
    }

    if (!_overLimitAnnounced) {
        _overLimitAnnounced = true;
        emit vehicleMissionOverLimit(problems.join(QStringLiteral("\n")));
    }
}

AeroraMissionValidationReport AeroraMissionChecks::_validate(const AeroraMissionSnapshot& mission,
                                                             const QGeoCoordinate& home) const
{
    // The declared command set is left out on purpose. It lists what the surface coverage pattern needs, not
    // everything a whole mission may hold, so takeoff and landing would be reported as unsupported.
    AeroraMissionValidator::Inputs inputs;
    inputs.mission = mission;
    inputs.firmwareTakesHomeItem = _firmwareTakesHomeItem;
    inputs.home = home;
    inputs.maximumHeightMeters = _maximumHeightMeters;
    inputs.maximumDistanceMeters = _maximumDistanceMeters;

    return AeroraMissionValidator::validate(inputs);
}

QStringList AeroraMissionChecks::_limitProblems(const AeroraMissionValidationReport& report, int itemNumberOffset)
{
    QStringList problems;
    for (const AeroraMissionCheck& check : report.checks()) {
        if (isLimit(check.id()) && check.isFailed()) {
            problems.append(QStringLiteral("%1: %2").arg(labelFor(check.id()), statusFor(check, itemNumberOffset)));
        }
    }
    return problems;
}

QVariantMap AeroraMissionChecks::_entry(const AeroraMissionCheck& check, int itemNumberOffset)
{
    return {
        {QStringLiteral("label"), labelFor(check.id())},
        {QStringLiteral("status"), statusFor(check, itemNumberOffset)},
        {QStringLiteral("problem"), check.isFailed()},
        {QStringLiteral("checked"), check.isPerformed()},
    };
}
