#include "AeroraFirmwarePlugin.h"

#include <chrono>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>

#include <QtCore/QString>
#include <QtPositioning/QGeoCoordinate>

#include "AeroraAirborneMonitor.h"
#include "AeroraAutoPilotPlugin.h"
#include "AeroraDualPowerConfiguration.h"
#include "AeroraFirmwareClaim.h"
#include "AeroraFreshness.h"
#include "AeroraMissionBridge.h"
#include "AeroraMissionChecks.h"
#include "AeroraNamedValueFactGroup.h"
#include "AeroraPayloadModel.h"
#include "AeroraPowerModel.h"
#include "AeroraSettings.h"
#include "AeroraTelemetrySet.h"
#include "AeroraToolIndicators.h"
#include "AeroraVehicleCapabilities.h"
#include "AeroraVehicleFactGroupRegistrar.h"
#include "AeroraVehicleLog.h"
#include "AeroraVehicleServices.h"
#include "AppMessages.h"
#include "Fact.h"
#include "MAVLinkLib.h"
#include "SettingsManager.h"
#include "Vehicle.h"

namespace {

constexpr float kNotSpecified = std::numeric_limits<float>::quiet_NaN();
constexpr float kPauseMission = 0.0f;
constexpr float kContinueMission = 1.0f;

/// A smaller change is the altitude slider's rounding or the aircraft's own drift, not a request.
constexpr double kMinimumAltitudeChangeMeters = 0.5;

class AeroraFirmwarePluginInstanceData : public FirmwarePluginInstanceData
{
public:
    using FirmwarePluginInstanceData::FirmwarePluginInstanceData;

    AeroraAirborneMonitor airborneMonitor;
};

struct PauseThenChangeAltitude
{
    Vehicle* vehicle = nullptr;
    double altitudeChange = 0.0;
};

void changeAltitude(Vehicle* vehicle, double altitudeChange)
{
    const double targetAltitude = vehicle->altitudeRelative()->rawValue().toDouble() + altitudeChange;
    if (!std::isfinite(targetAltitude)) {
        QGC::showAppMessage(AeroraFirmwarePlugin::tr("Unable to change altitude: the aircraft altitude is not known."));
        return;
    }

    vehicle->sendMavCommand(vehicle->defaultComponentId(), MAV_CMD_DO_CHANGE_ALTITUDE, true /* showError */,
                            static_cast<float>(targetAltitude), static_cast<float>(MAV_FRAME_GLOBAL_RELATIVE_ALT));
}

void pauseResult(void* data, int /*compId*/, const mavlink_command_ack_t& ack,
                 Vehicle::MavCmdResultFailureCode_t failureCode)
{
    const std::unique_ptr<PauseThenChangeAltitude> request(static_cast<PauseThenChangeAltitude*>(data));

    if (ack.result == MAV_RESULT_ACCEPTED) {
        if (std::abs(request->altitudeChange) >= kMinimumAltitudeChangeMeters) {
            changeAltitude(request->vehicle, request->altitudeChange);
        }
        return;
    }

    switch (failureCode) {
        case Vehicle::MavCmdResultCommandResultOnly:
            QGC::showAppMessage(AeroraFirmwarePlugin::tr("The aircraft refused to pause."));
            break;
        case Vehicle::MavCmdResultFailureNoResponseToCommand:
            QGC::showAppMessage(AeroraFirmwarePlugin::tr("The aircraft did not respond to the pause command."));
            break;
        case Vehicle::MavCmdResultFailureDuplicateCommand:
            QGC::showAppMessage(
                AeroraFirmwarePlugin::tr("Still waiting for the aircraft to answer the last pause command."));
            break;
        case Vehicle::MavCmdResultFailureAuthorizationDenied:
            QGC::showAppMessage(
                AeroraFirmwarePlugin::tr("Pause was not sent: you are not authorized to command this aircraft."));
            break;
    }
}

/// Attaches @a service under @a name, deleting it if the registry refuses.
///
/// attachService() only reparents on success, so a refused service would otherwise be left
/// unparented and leak. Mirrors the failure handling in AeroraMissionBridge::attachTo().
bool attachOrDelete(AeroraVehicleServices *services, const char *name, QObject *service)
{
    if (services->attachService(QString::fromUtf8(name), service)) {
        return true;
    }

    // attachService() has already warned with the reason. This only records the disposal.
    qCDebug(AeroraVehicleLog) << "discarding unattached service"
                              << "name:" << name;
    delete service;

    return false;
}

/// Publishes @a telemetrySet's registered fact groups into @a vehicle's own fact-group map.
///
/// This is the Q4-002 path made operational (ADR-016). The chain is
/// `AeroraTelemetrySet::publishTo()` → `AeroraVehicleFactGroupRegistrar` →
/// `Vehicle::_addFactGroup()`, and it is deliberately **not**
/// `FirmwarePlugin::factGroups()`: that seam takes no `Vehicle *` and the plugin behind it is
/// cached per firmware class, so groups returned through it would be shared by every vehicle of
/// that class.
///
/// Judges payload and power values old after ten of the configured report intervals, the rule the accepted
/// DG-FRS record settles. The payload and power models name their classes after the fact groups.
void applyUpdateInterval(AeroraFreshness* freshness, std::chrono::milliseconds interval)
{
    for (const char* const freshnessClass :
         {AeroraNamedValueFactGroup::kSystemFreshnessClass, AeroraNamedValueFactGroup::kPayloadGroupName,
          AeroraNamedValueFactGroup::kPowerGroupName}) {
        if (interval.count() > 0) {
            freshness->setThreshold(QString::fromLatin1(freshnessClass), interval * 10);
        } else {
            freshness->clearThreshold(QString::fromLatin1(freshnessClass));
        }
    }
}

void followUpdateIntervalSetting(AeroraFreshness* freshness)
{
    auto* const settings = qobject_cast<AeroraSettings*>(
        SettingsManager::instance()->value(QStringLiteral("aeroraSettings")).value<QObject*>());
    if (!settings) {
        return;
    }

    const auto apply = [freshness](const QVariant& intervalMs) {
        applyUpdateInterval(freshness, std::chrono::milliseconds(intervalMs.toUInt()));
    };
    Fact* const fact = settings->systemUpdateInterval();
    (void) QObject::connect(fact, &Fact::rawValueChanged, freshness, apply);
    apply(fact->rawValue());
}

/// Attaches the mission checks, which follow the operator's limits and the aircraft's home position.
void attachMissionChecks(AeroraVehicleServices* services, Vehicle* vehicle)
{
    AeroraMissionObserver* const observer = AeroraMissionBridge::observerFor(vehicle);
    if (!observer) {
        return;
    }

    auto* const checks = new AeroraMissionChecks(observer, vehicle->firmwarePlugin()->sendHomePositionToVehicle());
    if (!attachOrDelete(services, AeroraMissionChecks::kServiceName, checks)) {
        return;
    }

    (void) QObject::connect(vehicle, &Vehicle::homePositionChanged, checks, &AeroraMissionChecks::setVehicleHome);
    checks->setVehicleHome(vehicle->homePosition());

    if (auto* const settings = qobject_cast<AeroraSettings*>(
            SettingsManager::instance()->value(QStringLiteral("aeroraSettings")).value<QObject*>())) {
        const auto applyHeight = [checks](const QVariant& meters) { checks->setMaximumHeight(meters.toDouble()); };
        const auto applyDistance = [checks](const QVariant& meters) { checks->setMaximumDistance(meters.toDouble()); };
        (void) QObject::connect(settings->maxMissionHeight(), &Fact::rawValueChanged, checks, applyHeight);
        (void) QObject::connect(settings->maxMissionDistance(), &Fact::rawValueChanged, checks, applyDistance);
        applyHeight(settings->maxMissionHeight()->rawValue());
        applyDistance(settings->maxMissionDistance()->rawValue());
    }

    (void) QObject::connect(checks, &AeroraMissionChecks::vehicleMissionOverLimit, checks, [](const QString& problems) {
        QGC::showAppMessage(
            AeroraFirmwarePlugin::tr("The mission on the aircraft goes over your limits.\n%1").arg(problems));
    });
}

/// The registrar is stack-local, and that is the whole of its required lifetime. The contract on
/// `AeroraFactGroupRegistrar::registerFactGroup()` forbids retaining the groups, and
/// `FactGroup::_addFactGroup()` stores the `FactGroup` pointers rather than the registrar, so the
/// registrar has no work left once `publishTo()` returns. Ownership of the groups stays with the
/// `AeroraTelemetrySet`, which is a child of the vehicle's services object. Keeping the registrar
/// alive would mean putting telemetry-specific state on the generic services hub for diagnostics
/// the set already exposes through `isPublished()`.
void publishTelemetry(Vehicle *vehicle, AeroraTelemetrySet *telemetrySet)
{
    // One registrar per vehicle, built for this vehicle and holding nothing else. No static, no
    // cache, no shared instance.
    AeroraVehicleFactGroupRegistrar registrar(vehicle);

    if (telemetrySet->publishTo(registrar)) {
        qCDebug(AeroraVehicleLog) << "published Aerora telemetry"
                                  << "mavlinkSystemId:" << vehicle->id()
                                  << "groups:" << registrar.registeredNames();
        return;
    }

    // A refusal is a real failure rather than a quiet degradation: a consumer would otherwise look
    // for Aerora values in the telemetry value picker and the CSV record and not find them. The
    // registrar also refuses everything when AERORA_VEHICLE_FACTGROUP_FRIENDSHIP is absent, so the
    // build-level availability is reported alongside the names to tell the two cases apart.
    qCWarning(AeroraVehicleLog) << "Aerora telemetry publication incomplete"
                                << "mavlinkSystemId:" << vehicle->id()
                                << "refused:" << registrar.refusedNames()
                                << "registrationAvailable:"
                                << AeroraVehicleFactGroupRegistrar::isRegistrationAvailable();
}

} // namespace

AeroraFirmwarePlugin::AeroraFirmwarePlugin(QObject *parent)
    : FirmwarePlugin(parent)
{
    // Display only: flightModes() stays empty, so no mode change can be requested. A number missing here keeps
    // the base class's "Custom:0x.." text, so it is never shown as one of these three.
    _setModeEnumToModeStringMapping({
        {kManualMode, tr("Manual")},
        {kAutonomousMode, tr("Autonomous")},
        {kHybridMode, tr("Hybrid")},
    });
}

AeroraFirmwarePlugin::~AeroraFirmwarePlugin() = default;

void AeroraFirmwarePlugin::initializeVehicle(Vehicle *vehicle)
{
    if (!vehicle) {
        qCWarning(AeroraVehicleLog) << "initializeVehicle called with no vehicle";
        return;
    }

    FirmwarePlugin::initializeVehicle(vehicle);
    vehicle->setFirmwarePluginInstanceData(new AeroraFirmwarePluginInstanceData);

    AeroraVehicleServices *const services = AeroraVehicleServices::attachTo(vehicle);
    if (!services) {
        return;
    }

    // Resolves to nothing while no product profile is registered, which is the current state.
    // A later capability report retries resolution through AeroraVehicleServices.
    services->resolveProductProfile();

    // Before the offline-editing return below, because the capability inventory is attached on
    // that path too and the connection costs nothing when there is no indicator to re-offer.
    _installToolIndicatorInvalidation(services->capabilities());

    if (vehicle->isOfflineEditingVehicle()) {
        // The offline-editing vehicle exists so a plan can be built with no aircraft present. It
        // has no link, reports nothing, and its firmware class follows a settings value rather
        // than a heartbeat. Composing payload, power and telemetry onto it would create models
        // that can only ever read UNKNOWN, plus a freshness evaluator and its scheduler, for a
        // vehicle that is not one. Identity and capabilities stay attached because plan editing
        // legitimately reads them.
        qCDebug(AeroraVehicleLog) << "offline editing vehicle, domain services not composed";
        return;
    }

    attachDomainServices(services);
}

void AeroraFirmwarePlugin::attachDomainServices(AeroraVehicleServices *services)
{
    if (!services) {
        qCWarning(AeroraVehicleLog) << "attachDomainServices called with no services object";
        return;
    }

    if (services->service(QString::fromUtf8(AeroraTelemetrySet::kServiceName))) {
        qCDebug(AeroraVehicleLog) << "domain services already composed";
        return;
    }

    // Telemetry first, for two reasons: it owns the AeroraFreshness evaluator the two models below
    // require, and it is the set that gets published to the vehicle at the end of this function.
    //
    // AeroraTelemetrySet::factGroups() is never called here. That seam hands out the raw map and
    // seals the set without registering anything, and reaching it from
    // FirmwarePlugin::factGroups() is what would reintroduce the shared-plugin hazard. Publication
    // goes through AeroraVehicleFactGroupRegistrar instead - see publishTelemetry() below.
    auto *const telemetrySet = new AeroraTelemetrySet();
    if (!attachOrDelete(services, AeroraTelemetrySet::kServiceName, telemetrySet)) {
        return;
    }

    // Not owned by the models. AeroraReportedValue holds it as a QPointer and null-checks every
    // use, so the models stay correct whichever order the services are destroyed in.
    AeroraFreshness *const freshness = telemetrySet->freshness();
    followUpdateIntervalSetting(freshness);

    (void) telemetrySet->registerGroup(QString::fromLatin1(AeroraNamedValueFactGroup::kPayloadGroupName),
                                       AeroraNamedValueFactGroup::createPayloadGroup(freshness, telemetrySet));
    (void) telemetrySet->registerGroup(QString::fromLatin1(AeroraNamedValueFactGroup::kPowerGroupName),
                                       AeroraNamedValueFactGroup::createPowerGroup(freshness, telemetrySet));

    // Null until a capability is reported, which gates both models' optional surfaces off rather
    // than on. Absence of evidence is not permission.
    AeroraVehicleCapabilities *const capabilities = services->capabilities();

    (void) attachOrDelete(services,
                          AeroraPayloadModel::kServiceName,
                          new AeroraPayloadModel(freshness, capabilities));

    (void) attachOrDelete(services,
                          AeroraPowerModel::kServiceName,
                          new AeroraPowerModel(freshness, capabilities));

    // The remaining two steps need the vehicle itself. On the test path there is none, so there is
    // no MissionManager to observe and no vehicle to register fact groups on - a legitimate
    // absence rather than a failure.
    if (Vehicle *const vehicle = services->vehicle()) {
        // Configuration rather than reported state, so it reads parameters and needs the vehicle
        // the other two models do not. Attached here instead of beside AeroraPowerModel for that
        // reason alone; on the test path there is no vehicle and every reading stays unknown, which
        // is the correct state rather than a gap.
        (void) attachOrDelete(services, AeroraDualPowerConfiguration::kServiceName,
                              new AeroraDualPowerConfiguration(vehicle));

        // The bridge attaches its own observer under its own service name and parents itself to
        // that observer, so nothing here owns it.
        (void) AeroraMissionBridge::attachTo(vehicle);
        attachMissionChecks(services, vehicle);

        // Published last so every module composed above has already had its chance to register a
        // group. Publication seals the set, and sealing is one-way.
        publishTelemetry(vehicle, telemetrySet);
    }
}

AutoPilotPlugin *AeroraFirmwarePlugin::autopilotPlugin(Vehicle *vehicle) const
{
    if (!vehicle) {
        qCWarning(AeroraVehicleLog) << "cannot create the Aerora autopilot plugin, no vehicle";
        return nullptr;
    }

    // Parented to the vehicle, matching the base. Vehicle re-parents it to itself anyway and
    // deletes it in its own destructor (Vehicle.cc:145-146, :407).
    return new AeroraAutoPilotPlugin(vehicle, vehicle);
}

const QVariantList &AeroraFirmwarePlugin::toolIndicators(const Vehicle *vehicle)
{
    const QVariantList &baseIndicators = FirmwarePlugin::toolIndicators(vehicle);

    const QList<AeroraToolIndicators::IndicatorDescriptor> declared = AeroraToolIndicators::declaredIndicators();
    if (declared.isEmpty()) {
        // Aerora declares no indicator, so the base list is returned untouched rather than copied
        // into this object's member. Nothing is added and nothing is removed.
        return baseIndicators;
    }

    if (!vehicle) {
        // Without a vehicle there is no capability inventory, and a capability-gated indicator
        // must not be offered on no evidence.
        qCWarning(AeroraVehicleLog) << "no vehicle, Aerora tool indicators withheld";
        return baseIndicators;
    }

    const AeroraVehicleServices *const services = AeroraVehicleServices::forVehicle(vehicle);

    const AeroraVehicleCapabilities *const capabilities = services ? services->capabilities() : nullptr;

    _aeroraToolIndicators = baseIndicators;
    _aeroraToolIndicators.append(AeroraToolIndicators::urlsFor(declared, capabilities));

    return _aeroraToolIndicators;
}

void AeroraFirmwarePlugin::_installToolIndicatorInvalidation(AeroraVehicleCapabilities *capabilities)
{
    if (!capabilities || AeroraToolIndicators::declaredIndicators().isEmpty()) {
        return;
    }

    (void) connect(capabilities, &AeroraVehicleCapabilities::capabilityChanged,
                   this, &AeroraFirmwarePlugin::toolIndicatorsChanged);
    (void) connect(capabilities, &AeroraVehicleCapabilities::reportsCleared,
                   this, &AeroraFirmwarePlugin::toolIndicatorsChanged);
}

MAV_AUTOPILOT AeroraFirmwarePlugin::_autopilotType() const
{
    return QGCMAVLink::firmwareClassToAutopilot(AeroraFirmwareClaim::kFirmwareClass);
}

bool AeroraFirmwarePlugin::isCapable(const Vehicle* vehicle, FirmwareCapabilities capabilities) const
{
    if (!vehicle || !vehicle->multiRotor()) {
        return false;
    }

    // TakeoffVehicleCapability stays off: it is about plans, and would make every new plan start with a takeoff item.
    const int available = GuidedModeCapability | PauseVehicleCapability | GuidedTakeoffCapability;
    return (capabilities & available) == capabilities;
}

bool AeroraFirmwarePlugin::adjustIncomingMavlinkMessage(Vehicle* vehicle, mavlink_message_t* message)
{
    if (!vehicle || !message || (message->compid != vehicle->defaultComponentId())) {
        return true;
    }

    // Null while the Vehicle constructor is still running, before initializeVehicle().
    if (auto* const instanceData =
            dynamic_cast<AeroraFirmwarePluginInstanceData*>(vehicle->firmwarePluginInstanceData())) {
        if (const std::optional<bool> airborne = instanceData->airborneMonitor.observe(*message)) {
            vehicle->_setFlying(*airborne);
        }
    }

    return true;
}

void AeroraFirmwarePlugin::guidedModeTakeoff(Vehicle* vehicle, double takeoffAltRel) const
{
    if (!vehicle->armed()) {
        QGC::showAppMessage(tr("Arm the aircraft before taking off."));
        return;
    }
    if (!std::isfinite(takeoffAltRel) || (takeoffAltRel <= 0.0)) {
        QGC::showAppMessage(tr("Unable to take off: the takeoff altitude must be above the ground."));
        return;
    }

    vehicle->sendMavCommand(vehicle->defaultComponentId(), MAV_CMD_NAV_TAKEOFF, true /* showError */,
                            0.0f,                                         // pitch
                            0.0f, 0.0f,                                   // unused
                            kNotSpecified, kNotSpecified, kNotSpecified,  // yaw, latitude, longitude: keep current
                            static_cast<float>(takeoffAltRel));
}

void AeroraFirmwarePlugin::guidedModeLand(Vehicle* vehicle) const
{
    vehicle->sendMavCommand(vehicle->defaultComponentId(), MAV_CMD_NAV_LAND, true /* showError */,
                            0.0f,            // abort altitude: aircraft default
                            static_cast<float>(PRECISION_LAND_MODE_DISABLED), 0.0f, kNotSpecified, kNotSpecified,
                            kNotSpecified);  // yaw, latitude, longitude: keep current
}

void AeroraFirmwarePlugin::guidedModeRTL(Vehicle* vehicle, bool smartRTL) const
{
    Q_UNUSED(smartRTL);  // Never offered: supportsSmartRTL() is false.

    vehicle->sendMavCommand(vehicle->defaultComponentId(), MAV_CMD_NAV_RETURN_TO_LAUNCH, true /* showError */);
}

void AeroraFirmwarePlugin::pauseVehicle(Vehicle* vehicle) const
{
    vehicle->sendMavCommand(vehicle->defaultComponentId(), MAV_CMD_DO_PAUSE_CONTINUE, true /* showError */,
                            kPauseMission);
}

void AeroraFirmwarePlugin::guidedModeChangeAltitude(Vehicle* vehicle, double altitudeChange, bool pauseVehicle)
{
    if (!pauseVehicle) {
        changeAltitude(vehicle, altitudeChange);
        return;
    }

    Vehicle::MavCmdAckHandlerInfo_t handlerInfo = {};
    handlerInfo.resultHandler = pauseResult;
    handlerInfo.resultHandlerData = new PauseThenChangeAltitude{vehicle, altitudeChange};
    vehicle->sendMavCommandWithHandler(&handlerInfo, vehicle->defaultComponentId(), MAV_CMD_DO_PAUSE_CONTINUE,
                                       kPauseMission);
}

bool AeroraFirmwarePlugin::guidedModeGotoLocation(Vehicle* vehicle, const QGeoCoordinate& gotoCoord,
                                                  double forwardFlightLoiterRadius) const
{
    Q_UNUSED(forwardFlightLoiterRadius);

    if (!(vehicle->capabilityBits() & MAV_PROTOCOL_CAPABILITY_COMMAND_INT)) {
        QGC::showAppMessage(tr("Unable to go to location: this aircraft cannot receive a precise position."));
        return false;
    }

    const double altitude = vehicle->altitudeRelative()->rawValue().toDouble();
    if (!std::isfinite(altitude)) {
        QGC::showAppMessage(tr("Unable to go to location: the aircraft altitude is not known."));
        return false;
    }

    vehicle->sendMavCommandInt(
        vehicle->defaultComponentId(), MAV_CMD_DO_REPOSITION, MAV_FRAME_GLOBAL_RELATIVE_ALT, true /* showError */,
        -1.0f,  // speed: aircraft default
        static_cast<float>(MAV_DO_REPOSITION_FLAGS_CHANGE_MODE),
        0.0f,   // loiter radius: fixed wing only
        kNotSpecified, gotoCoord.latitude(), gotoCoord.longitude(), static_cast<float>(altitude));
    return true;
}

void AeroraFirmwarePlugin::startMission(Vehicle* vehicle) const
{
    if (!isCapable(vehicle, GuidedModeCapability)) {
        FirmwarePlugin::startMission(vehicle);
        return;
    }
    if (!vehicle->armed()) {
        QGC::showAppMessage(tr("Arm the aircraft before starting the mission."));
        return;
    }

    if (vehicle->flying()) {
        vehicle->sendMavCommand(vehicle->defaultComponentId(), MAV_CMD_DO_PAUSE_CONTINUE, true /* showError */,
                                kContinueMission);
    } else {
        vehicle->sendMavCommand(vehicle->defaultComponentId(), MAV_CMD_MISSION_START, true /* showError */);
    }
}
