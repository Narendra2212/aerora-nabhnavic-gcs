#include "AeroraSurfaceCoverageComplexItem.h"

#include <limits>

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

#include "AeroraSurfaceObstruction.h"
#include "JsonParsing.h"
#include "MissionController.h"
#include "MissionItem.h"
#include "PlanMasterController.h"
#include "QGCLoggingCategory.h"

QGC_LOGGING_CATEGORY(AeroraSurfaceCoverageLog, "aerora.mission.surfacecoverage")

namespace {

/// Plan-file version. Bumped only on a breaking change to the keys below, because a saved plan that
/// loads with the wrong shape is worse than one that refuses.
constexpr int kPlanFileVersion = 1;

/// Mission items a single pass layer contributes: one waypoint per flight-polygon vertex, plus one
/// to close the loop back to the first.
int itemsPerLayer(int vertexCount)
{
    return vertexCount > 0 ? vertexCount + 1 : 0;
}

}  // namespace

AeroraSurfaceCoverageComplexItem::AeroraSurfaceCoverageComplexItem(PlanMasterController* masterController, bool flyView,
                                                                   const QString& kmlOrSHPFile)
    : ComplexMissionItem(masterController, flyView)
    , _metaDataMap(
          FactMetaData::createMapFromJsonFile(QStringLiteral(":/json/AeroraSurfaceCoverage.SettingsGroup.json"), this))
    , _workingDistanceFact(settingsGroup, _metaDataMap[workingDistanceName])
    , _passIntervalFact(settingsGroup, _metaDataMap[passIntervalName])
    , _actionIntervalFact(settingsGroup, _metaDataMap[actionIntervalName])
    , _surfaceHeightFact(settingsGroup, _metaDataMap[surfaceHeightName])
    , _startAltitudeFact(settingsGroup, _metaDataMap[startAltitudeName])
    , _entryAltitudeFact(settingsGroup, _metaDataMap[entryAltitudeName])
    , _passSpeedFact(settingsGroup, _metaDataMap[passSpeedName])
    , _passDirectionFact(settingsGroup, _metaDataMap[passDirectionName])
    , _capabilityRequiredFact(settingsGroup, _metaDataMap[capabilityRequiredName])
{
    Q_UNUSED(kmlOrSHPFile)

    _editorQml = QStringLiteral("qrc:/qml/Aerora/Controls/AeroraSurfaceCoverageEditor.qml");

    // No default is applied to any Fact here, deliberately. Every limit is an operating limit of the
    // applicator working envelope and none is issued, so each starts at the metadata's zero
    // (P7-NOINV-002). Seeding entryAltitude from defaultMissionItemAltitude the way StructureScan
    // does would make one parameter look configured while the rest are not.

    const QList<Fact*> parameterFacts = {&_workingDistanceFact, &_passIntervalFact,  &_actionIntervalFact,
                                         &_surfaceHeightFact,   &_startAltitudeFact, &_entryAltitudeFact,
                                         &_passSpeedFact,       &_passDirectionFact, &_capabilityRequiredFact};
    for (Fact* fact : parameterFacts) {
        connect(fact, &Fact::valueChanged, this, &AeroraSurfaceCoverageComplexItem::_setDirty);
    }

    // The flight path is the worked surface standing off by workingDistance, so it is rebuilt when
    // either the geometry or the standoff changes.
    connect(&_surfacePolygon, &QGCMapPolygon::pathChanged, this,
            &AeroraSurfaceCoverageComplexItem::_rebuildFlightPolygon);
    connect(&_workingDistanceFact, &Fact::valueChanged, this, &AeroraSurfaceCoverageComplexItem::_rebuildFlightPolygon);

    connect(&_surfacePolygon, &QGCMapPolygon::dirtyChanged, this,
            &AeroraSurfaceCoverageComplexItem::_polygonDirtyChanged);
    connect(&_surfacePolygon, &QGCMapPolygon::isValidChanged, this,
            &AeroraSurfaceCoverageComplexItem::readyForSaveStateChanged);

    // Layer count, and therefore the item count, depends on both of these.
    connect(&_surfacePolygon, &QGCMapPolygon::countChanged, this,
            &AeroraSurfaceCoverageComplexItem::_updateLastSequenceNumber);
    connect(&_surfaceHeightFact, &Fact::valueChanged, this,
            &AeroraSurfaceCoverageComplexItem::_updateLastSequenceNumber);
    connect(&_passIntervalFact, &Fact::valueChanged, this,
            &AeroraSurfaceCoverageComplexItem::_updateLastSequenceNumber);

    connect(this, &AeroraSurfaceCoverageComplexItem::coordinateChanged, this,
            &AeroraSurfaceCoverageComplexItem::entryCoordinateChanged);
    connect(this, &AeroraSurfaceCoverageComplexItem::coordinateChanged, this,
            &AeroraSurfaceCoverageComplexItem::exitCoordinateChanged);
}

AeroraSurfaceCoverageComplexItem::~AeroraSurfaceCoverageComplexItem() = default;

QString AeroraSurfaceCoverageComplexItem::mapVisualQML() const
{
    // Fully qualified, not a bare filename. Upstream returns bare names that resolve relative to the
    // document holding the Loader, which works only because upstream visuals sit beside their
    // loaders. This one lives in the Aerora module, so a bare name would resolve against
    // src/PlanView/ and find nothing, with no error.
    return QStringLiteral("qrc:/qml/Aerora/Controls/AeroraSurfaceCoverageMapVisual.qml");
}

QString AeroraSurfaceCoverageComplexItem::geoMapVisualQML() const
{
    // Supplied rather than inherited. GeoMapMissionItems.qml guards on a non-empty string, so an
    // item without one is invisible on the GeoMap engine with no error of any kind — and the engine
    // is selected by flyViewSettings.useGeoMapEngine, so the item would work for one operator and be
    // invisible to another.
    return QStringLiteral("qrc:/qml/Aerora/Controls/AeroraSurfaceCoverageGeoMapVisual.qml");
}

int AeroraSurfaceCoverageComplexItem::layerCount() const
{
    const double surfaceHeight = _surfaceHeightFact.rawValue().toDouble();
    const double passInterval = _passIntervalFact.rawValue().toDouble();

    // Both start at zero because no limit is issued. Returning zero rather than dividing is what
    // keeps an unconfigured item from reporting a layer count, and the plan unflyable rather than
    // apparently flyable.
    if (surfaceHeight <= 0.0 || passInterval <= 0.0) {
        return 0;
    }

    return static_cast<int>(std::floor(surfaceHeight / passInterval)) + 1;
}

void AeroraSurfaceCoverageComplexItem::_rebuildFlightPolygon()
{
    _flightPolygon = _surfacePolygon;

    const double workingDistance = _workingDistanceFact.rawValue().toDouble();
    if (workingDistance > 0.0) {
        _flightPolygon.offset(workingDistance);
    }

    emit coordinateChanged(coordinate());
    _updateLastSequenceNumber();
}

void AeroraSurfaceCoverageComplexItem::_updateLastSequenceNumber()
{
    emit lastSequenceNumberChanged(lastSequenceNumber());

    // The layer count moves with the same inputs, and the editor binds to it to report an
    // unconfigured item.
    emit layerCountChanged();
}

void AeroraSurfaceCoverageComplexItem::_polygonDirtyChanged(bool dirty)
{
    if (dirty) {
        setDirty(true);
    }
}

void AeroraSurfaceCoverageComplexItem::_setDirty()
{
    setDirty(true);
}

void AeroraSurfaceCoverageComplexItem::setDirty(bool dirty)
{
    if (_dirty == dirty) {
        return;
    }

    _dirty = dirty;
    if (!dirty) {
        _surfacePolygon.setDirty(false);
        for (int i = 0; i < _obstructions.count(); i++) {
            if (auto* obstruction = _obstructions.value<AeroraSurfaceObstruction*>(i)) {
                obstruction->setDirty(false);
            }
        }
    }

    emit dirtyChanged(_dirty);
}

void AeroraSurfaceCoverageComplexItem::setSequenceNumber(int sequenceNumber)
{
    if (_sequenceNumber == sequenceNumber) {
        return;
    }

    _sequenceNumber = sequenceNumber;
    emit sequenceNumberChanged(sequenceNumber);
    emit lastSequenceNumberChanged(lastSequenceNumber());
}

int AeroraSurfaceCoverageComplexItem::lastSequenceNumber() const
{
    // One entry waypoint, plus the layers. A speed change is emitted only when a speed is set, so it
    // is counted on the same condition rather than unconditionally.
    int itemCount = 1;
    if (_passSpeedFact.rawValue().toDouble() > 0.0) {
        itemCount++;
    }
    itemCount += itemsPerLayer(_flightPolygon.count()) * layerCount();

    return _sequenceNumber + itemCount - 1;
}

QGeoCoordinate AeroraSurfaceCoverageComplexItem::coordinate() const
{
    return _flightPolygon.count() > 0 ? _flightPolygon.vertexCoordinate(0) : QGeoCoordinate();
}

QGeoCoordinate AeroraSurfaceCoverageComplexItem::entryCoordinate() const
{
    return coordinate();
}

QGeoCoordinate AeroraSurfaceCoverageComplexItem::exitCoordinate() const
{
    // The last pass ends where it began, so the exit is the entry vertex at the topmost layer. The
    // coordinate is the same point on the ground; the altitude differs and is reported by
    // amslExitAlt().
    return coordinate();
}

void AeroraSurfaceCoverageComplexItem::setCoordinate(const QGeoCoordinate& coordinate)
{
    const QGeoCoordinate oldCoordinate = this->coordinate();
    if (!oldCoordinate.isValid() || !coordinate.isValid() || !_surfacePolygon.isValid()) {
        return;
    }

    // Translates the whole worked surface rather than one vertex, which is what dragging the item
    // means. Obstructions are deliberately not translated: they are positions on the asset, and the
    // operator moving the asset outline has not said the exclusions moved with it.
    const double distanceMeters = oldCoordinate.distanceTo(coordinate);
    const double azimuthDegrees = oldCoordinate.azimuthTo(coordinate);

    const QList<QGeoCoordinate> vertices = _surfacePolygon.coordinateList();
    QList<QGeoCoordinate> translated;
    translated.reserve(vertices.count());
    for (const QGeoCoordinate& vertex : vertices) {
        translated.append(vertex.atDistanceAndAzimuth(distanceMeters, azimuthDegrees));
    }

    _surfacePolygon.setPath(translated);
}

double AeroraSurfaceCoverageComplexItem::editableAlt() const
{
    return _entryAltitudeFact.rawValue().toDouble();
}

double AeroraSurfaceCoverageComplexItem::amslEntryAlt() const
{
    return _entryAltitudeFact.rawValue().toDouble() +
           _masterController->missionController()->plannedHomePosition().altitude();
}

double AeroraSurfaceCoverageComplexItem::amslExitAlt() const
{
    return _topPassAltitude() + _masterController->missionController()->plannedHomePosition().altitude();
}

double AeroraSurfaceCoverageComplexItem::_topPassAltitude() const
{
    const int layers = layerCount();
    if (layers <= 0) {
        return _startAltitudeFact.rawValue().toDouble();
    }

    return _startAltitudeFact.rawValue().toDouble() + (_passIntervalFact.rawValue().toDouble() * (layers - 1));
}

double AeroraSurfaceCoverageComplexItem::minAMSLAltitude() const
{
    const double minAlt = qMin(_startAltitudeFact.rawValue().toDouble(), _entryAltitudeFact.rawValue().toDouble());
    return minAlt + _masterController->missionController()->plannedHomePosition().altitude();
}

double AeroraSurfaceCoverageComplexItem::maxAMSLAltitude() const
{
    const double maxAlt = qMax(_topPassAltitude(), _entryAltitudeFact.rawValue().toDouble());
    return maxAlt + _masterController->missionController()->plannedHomePosition().altitude();
}

void AeroraSurfaceCoverageComplexItem::applyNewAltitude(double newAltitude)
{
    _entryAltitudeFact.setRawValue(newAltitude);
}

double AeroraSurfaceCoverageComplexItem::complexDistance() const
{
    // Horizontal distance only: the perimeter of one pass times the number of passes. The vertical
    // climb between layers is not added, because complexDistance() feeds a ground-track estimate.
    double perimeter = 0.0;
    const QList<QGeoCoordinate> vertices = _flightPolygon.coordinateList();
    for (int i = 0; i < vertices.count(); i++) {
        const QGeoCoordinate& from = vertices[i];
        const QGeoCoordinate& to = vertices[(i + 1) % vertices.count()];
        perimeter += from.distanceTo(to);
    }

    return perimeter * layerCount();
}

double AeroraSurfaceCoverageComplexItem::greatestDistanceTo(const QGeoCoordinate& other) const
{
    double greatest = 0.0;
    for (const QGeoCoordinate& vertex : _flightPolygon.coordinateList()) {
        greatest = qMax(greatest, vertex.distanceTo(other));
    }
    return greatest;
}

double AeroraSurfaceCoverageComplexItem::specifiedFlightSpeed()
{
    const double passSpeed = _passSpeedFact.rawValue().toDouble();

    // No speed set means "do not specify", which the base signals with NaN. Returning zero would
    // read as a commanded stop.
    return passSpeed > 0.0 ? passSpeed : std::numeric_limits<double>::quiet_NaN();
}

double AeroraSurfaceCoverageComplexItem::specifiedGimbalYaw()
{
    // The station holds no gimbal position for this item. DG-MIS routes attention through
    // MAV_CMD_DO_SET_ROI_LOCATION, which the station may not emit, so there is nothing to report.
    return std::numeric_limits<double>::quiet_NaN();
}

double AeroraSurfaceCoverageComplexItem::specifiedGimbalPitch()
{
    return std::numeric_limits<double>::quiet_NaN();
}

double AeroraSurfaceCoverageComplexItem::additionalTimeDelay() const
{
    // No loiter is planned by this item. Station-keeping is MAV_CMD_NAV_LOITER_TIME, which the
    // command set records and the station may not emit.
    return 0.0;
}

void AeroraSurfaceCoverageComplexItem::save(QJsonArray& missionItems)
{
    QJsonObject saveObject;

    saveObject[JsonParsing::jsonVersionKey] = kPlanFileVersion;
    saveObject[VisualMissionItem::jsonTypeKey] = VisualMissionItem::jsonTypeComplexItemValue;
    saveObject[ComplexMissionItem::jsonComplexItemTypeKey] = jsonComplexItemTypeValue;

    saveObject[workingDistanceName] = _workingDistanceFact.rawValue().toDouble();
    saveObject[passIntervalName] = _passIntervalFact.rawValue().toDouble();
    saveObject[actionIntervalName] = _actionIntervalFact.rawValue().toDouble();
    saveObject[surfaceHeightName] = _surfaceHeightFact.rawValue().toDouble();
    saveObject[startAltitudeName] = _startAltitudeFact.rawValue().toDouble();
    saveObject[entryAltitudeName] = _entryAltitudeFact.rawValue().toDouble();
    saveObject[passSpeedName] = _passSpeedFact.rawValue().toDouble();
    saveObject[passDirectionName] = _passDirectionFact.rawValue().toInt();

    // A string, not a number: the capability token is opaque and resolved by the payload controller.
    saveObject[capabilityRequiredName] = _capabilityRequiredFact.rawValue().toString();

    // The worked surface goes in under QGCMapPolygon's own key, so the geometry round-trips through
    // the mechanism already in the plan format.
    _surfacePolygon.saveToJson(saveObject);

    QJsonArray obstructionArray;
    for (int i = 0; i < _obstructions.count(); i++) {
        if (auto* obstruction = _obstructions.value<AeroraSurfaceObstruction*>(i)) {
            QJsonObject obstructionObject;
            obstruction->save(obstructionObject);
            obstructionArray.append(obstructionObject);
        }
    }
    saveObject[_jsonObstructionsKey] = obstructionArray;

    missionItems.append(saveObject);
}

bool AeroraSurfaceCoverageComplexItem::load(const QJsonObject& complexObject, int sequenceNumber, QString& errorString)
{
    _clearObstructions();
    _surfacePolygon.clear();

    const QList<JsonParsing::KeyValidateInfo> keyInfoList = {
        {JsonParsing::jsonVersionKey, QJsonValue::Double, true},
        {VisualMissionItem::jsonTypeKey, QJsonValue::String, true},
        {ComplexMissionItem::jsonComplexItemTypeKey, QJsonValue::String, true},
        {QGCMapPolygon::jsonPolygonKey, QJsonValue::Array, true},
        {workingDistanceName, QJsonValue::Double, true},
        {passIntervalName, QJsonValue::Double, true},
        {actionIntervalName, QJsonValue::Double, true},
        {surfaceHeightName, QJsonValue::Double, true},
        {startAltitudeName, QJsonValue::Double, true},
        {entryAltitudeName, QJsonValue::Double, true},
        {passSpeedName, QJsonValue::Double, true},
        {passDirectionName, QJsonValue::Double, true},
        {capabilityRequiredName, QJsonValue::String, true},
        {_jsonObstructionsKey, QJsonValue::Array, true},
    };
    if (!JsonParsing::validateKeys(complexObject, keyInfoList, errorString)) {
        return false;
    }

    const QString itemType = complexObject[VisualMissionItem::jsonTypeKey].toString();
    const QString complexType = complexObject[ComplexMissionItem::jsonComplexItemTypeKey].toString();
    if (itemType != VisualMissionItem::jsonTypeComplexItemValue || complexType != jsonComplexItemTypeValue) {
        errorString =
            tr("Not a %1 item: %2:%3").arg(QString::fromLatin1(jsonComplexItemTypeValue), itemType, complexType);
        return false;
    }

    const int version = complexObject[JsonParsing::jsonVersionKey].toInt();
    if (version != kPlanFileVersion) {
        errorString = tr("%1 version %2 not supported").arg(QString::fromLatin1(jsonComplexItemTypeValue)).arg(version);
        return false;
    }

    setSequenceNumber(sequenceNumber);

    _workingDistanceFact.setRawValue(complexObject[workingDistanceName].toDouble());
    _passIntervalFact.setRawValue(complexObject[passIntervalName].toDouble());
    _actionIntervalFact.setRawValue(complexObject[actionIntervalName].toDouble());
    _surfaceHeightFact.setRawValue(complexObject[surfaceHeightName].toDouble());
    _startAltitudeFact.setRawValue(complexObject[startAltitudeName].toDouble());
    _entryAltitudeFact.setRawValue(complexObject[entryAltitudeName].toDouble());
    _passSpeedFact.setRawValue(complexObject[passSpeedName].toDouble());
    _passDirectionFact.setRawValue(complexObject[passDirectionName].toInt());
    _capabilityRequiredFact.setRawValue(complexObject[capabilityRequiredName].toString());

    if (!_surfacePolygon.loadFromJson(complexObject, true /* required */, errorString)) {
        _surfacePolygon.clear();
        return false;
    }

    const QJsonArray obstructionArray = complexObject[_jsonObstructionsKey].toArray();
    for (const QJsonValue& obstructionValue : obstructionArray) {
        if (!obstructionValue.isObject()) {
            errorString = tr("Obstruction entry is not an object");
            _clearObstructions();
            _surfacePolygon.clear();
            return false;
        }

        auto* obstruction = new AeroraSurfaceObstruction(this);
        if (!obstruction->load(obstructionValue.toObject(), errorString)) {
            // One malformed exclusion invalidates the plan rather than loading a surface with a
            // missing standoff, which an operator would read as "no exclusion there".
            delete obstruction;
            _clearObstructions();
            _surfacePolygon.clear();
            return false;
        }
        _obstructions.append(obstruction);
    }

    _rebuildFlightPolygon();
    setDirty(false);

    return true;
}

void AeroraSurfaceCoverageComplexItem::_clearObstructions()
{
    _obstructions.clearAndDeleteContents();
}

void AeroraSurfaceCoverageComplexItem::appendMissionItems(QList<MissionItem*>& items, QObject* missionItemParent)
{
    const int layers = layerCount();
    if (layers <= 0 || _flightPolygon.count() == 0) {
        // Nothing is emitted for an unconfigured item. DG-MIS issues no limit for any parameter, so
        // surfaceHeight and passInterval start at zero and a plan built on them has no passes. An
        // empty contribution is what keeps that plan from looking flyable.
        qCDebug(AeroraSurfaceCoverageLog) << "no passes to emit:"
                                          << "layers" << layers << "flight vertices" << _flightPolygon.count();
        return;
    }

    int seqNum = _sequenceNumber;

    // Entry waypoint, at the entry altitude rather than the first pass altitude: the aircraft
    // reaches the standoff before it starts working the surface.
    const QGeoCoordinate entryCoord = _flightPolygon.vertexCoordinate(0);
    items.append(new MissionItem(seqNum++, MAV_CMD_NAV_WAYPOINT, MAV_FRAME_GLOBAL_RELATIVE_ALT,
                                 0.0,                                       // no hold time
                                 0.0,                                       // default acceptance radius
                                 0.0,                                       // pass through
                                 std::numeric_limits<double>::quiet_NaN(),  // yaw unchanged
                                 entryCoord.latitude(), entryCoord.longitude(),
                                 _entryAltitudeFact.rawValue().toDouble(),
                                 true,   // autoContinue
                                 false,  // isCurrentItem
                                 missionItemParent));

    const double passSpeed = _passSpeedFact.rawValue().toDouble();
    if (passSpeed > 0.0) {
        items.append(new MissionItem(seqNum++, MAV_CMD_DO_CHANGE_SPEED, MAV_FRAME_MISSION,
                                     1.0,        // ground speed
                                     passSpeed,  // m/s
                                     -1.0,       // throttle unchanged
                                     0.0,        // absolute, not relative
                                     0.0, 0.0, 0.0,
                                     true,       // autoContinue
                                     false,      // isCurrentItem
                                     missionItemParent));
    }

    // Passes, stacked upward from startAltitude at passInterval spacing.
    //
    // No payload actuation is emitted here, and that is the decision rather than an omission.
    // DG-MIS § 6 routes actuation through a capability token the payload controller resolves, and
    // records stationMayEmit false for MAV_CMD_DO_SET_ACTUATOR, MAV_CMD_DO_SET_SERVO and
    // MAV_CMD_DO_SET_CAM_TRIGG_DIST. actionInterval is therefore carried in the plan and read by the
    // payload controller, not turned into a trigger command here. The station supervises and
    // firmware actuates.
    const double startAltitude = _startAltitudeFact.rawValue().toDouble();
    const double passInterval = _passIntervalFact.rawValue().toDouble();

    for (int layer = 0; layer < layers; layer++) {
        const double layerAltitude = startAltitude + (passInterval * layer);

        // One waypoint per vertex, then back to the first, so each layer is a closed circuit of the
        // standoff polygon.
        for (int vertex = 0; vertex <= _flightPolygon.count(); vertex++) {
            const QGeoCoordinate coord = _flightPolygon.vertexCoordinate(vertex % _flightPolygon.count());
            items.append(new MissionItem(seqNum++, MAV_CMD_NAV_WAYPOINT, MAV_FRAME_GLOBAL_RELATIVE_ALT, 0.0, 0.0, 0.0,
                                         std::numeric_limits<double>::quiet_NaN(), coord.latitude(), coord.longitude(),
                                         layerAltitude, true, false, missionItemParent));
        }
    }
}
