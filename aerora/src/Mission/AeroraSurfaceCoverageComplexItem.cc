#include "AeroraSurfaceCoverageComplexItem.h"

#include <algorithm>
#include <limits>

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QLineF>
#include <QtCore/QPointF>
#include <QtGui/QPolygonF>

#include "AeroraSurfaceObstruction.h"
#include "JsonParsing.h"
#include "MissionController.h"
#include "MissionItem.h"
#include "PlanMasterController.h"
#include "QGCGeo.h"
#include "QGCLoggingCategory.h"
#include "SimpleMissionItem.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(AeroraSurfaceCoverageLog, "aerora.mission.surfacecoverage")

namespace {

/// Mission items a single pass layer contributes: one waypoint per flight-polygon vertex, plus one
/// to close the loop back to the first.
int itemsPerLayer(int vertexCount)
{
    return vertexCount > 0 ? vertexCount + 1 : 0;
}

/// Local east/north position in metres relative to \a origin.
QPointF toLocalMetres(const QGeoCoordinate& coordinate, const QGeoCoordinate& origin)
{
    double north = 0.0;
    double east = 0.0;
    double down = 0.0;
    QGCGeo::convertGeoToNed(coordinate, origin, north, east, down);
    return QPointF(east, north);
}

QPolygonF toLocalMetres(const QList<QGeoCoordinate>& coordinates, const QGeoCoordinate& origin)
{
    QPolygonF polygon;
    for (const QGeoCoordinate& coordinate : coordinates) {
        polygon.append(toLocalMetres(coordinate, origin));
    }
    return polygon;
}

double distanceToSegment(const QPointF& point, const QLineF& segment)
{
    const QPointF direction = segment.p2() - segment.p1();
    const double lengthSquared = QPointF::dotProduct(direction, direction);
    if (lengthSquared <= 0.0) {
        return QLineF(point, segment.p1()).length();
    }
    const double along = std::clamp(QPointF::dotProduct(point - segment.p1(), direction) / lengthSquared, 0.0, 1.0);
    return QLineF(point, segment.p1() + (direction * along)).length();
}

/// Shortest distance from \a segment to the filled \a polygon. Zero when they touch or overlap.
double distanceToPolygon(const QLineF& segment, const QPolygonF& polygon)
{
    if (polygon.containsPoint(segment.p1(), Qt::OddEvenFill)) {
        return 0.0;
    }

    double shortest = std::numeric_limits<double>::max();
    for (int i = 0; i < polygon.count(); i++) {
        const QLineF edge(polygon[i], polygon[(i + 1) % polygon.count()]);
        if (segment.intersects(edge) == QLineF::BoundedIntersection) {
            return 0.0;
        }
        shortest = std::min({shortest, distanceToSegment(segment.p1(), edge), distanceToSegment(segment.p2(), edge),
                             distanceToSegment(edge.p1(), segment), distanceToSegment(edge.p2(), segment)});
    }
    return shortest;
}

/// Shortest distance from the closed \a path to the filled \a polygon.
double distanceToPolygon(const QPolygonF& path, const QPolygonF& polygon)
{
    double shortest = std::numeric_limits<double>::max();
    for (int i = 0; i < path.count(); i++) {
        shortest = std::min(shortest, distanceToPolygon(QLineF(path[i], path[(i + 1) % path.count()]), polygon));
    }
    return shortest;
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

    // Altitudes decide which obstructions the path clears. The other inputs arrive through
    // _rebuildFlightPolygon() and layerCountChanged.
    for (Fact* fact : {&_startAltitudeFact, &_entryAltitudeFact}) {
        connect(fact, &Fact::valueChanged, this, &AeroraSurfaceCoverageComplexItem::_pathInputsChanged);
    }
    connect(this, &AeroraSurfaceCoverageComplexItem::layerCountChanged, this,
            &AeroraSurfaceCoverageComplexItem::_pathInputsChanged);

    // Emitted after any leg in the plan has moved, so travel legs are checked again.
    connect(_missionController, &MissionController::recalcTerrainProfile, this,
            &AeroraSurfaceCoverageComplexItem::_pathInputsChanged);

    // The planner draws and measures the legs to and from this item from these.
    connect(&_entryAltitudeFact, &Fact::valueChanged, this, &AeroraSurfaceCoverageComplexItem::_amslEntryAltChanged);
    connect(&_startAltitudeFact, &Fact::valueChanged, this, &AeroraSurfaceCoverageComplexItem::_amslExitAltChanged);
    connect(this, &AeroraSurfaceCoverageComplexItem::layerCountChanged, this,
            &AeroraSurfaceCoverageComplexItem::_amslExitAltChanged);
    connect(this, &AeroraSurfaceCoverageComplexItem::layerCountChanged, this,
            &AeroraSurfaceCoverageComplexItem::complexDistanceChanged);
    for (const auto altitudeChanged : {&AeroraSurfaceCoverageComplexItem::amslEntryAltChanged,
                                       &AeroraSurfaceCoverageComplexItem::amslExitAltChanged}) {
        connect(this, altitudeChanged, this, &AeroraSurfaceCoverageComplexItem::minAMSLAltitudeChanged);
        connect(this, altitudeChanged, this, &AeroraSurfaceCoverageComplexItem::maxAMSLAltitudeChanged);
    }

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
        // offset() moves outward only for clockwise winding, and an outline can be traced either way.
        _flightPolygon.verifyClockwiseWinding();
        _flightPolygon.offset(workingDistance);
    }

    emit coordinateChanged(coordinate());
    emit greatestDistanceToChanged();
    _updateLastSequenceNumber();

    // The planner neither draws nor measures the legs to and from an incomplete item.
    const bool incomplete = !_surfacePolygon.isValid();
    if (_isIncomplete != incomplete) {
        _isIncomplete = incomplete;
        emit isIncompleteChanged();
    }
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

    saveObject[JsonParsing::jsonVersionKey] = planFileVersion;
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
    if (version != planFileVersion) {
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
        _appendObstruction(obstruction);
    }

    _rebuildFlightPolygon();
    setDirty(false);

    return true;
}

void AeroraSurfaceCoverageComplexItem::_clearObstructions()
{
    setEditedObstruction(-1);
    _obstructions.clearAndDeleteContents();
    _pathInputsChanged();
}

void AeroraSurfaceCoverageComplexItem::_appendObstruction(AeroraSurfaceObstruction* obstruction)
{
    obstruction->setParent(this);

    connect(obstruction, &AeroraSurfaceObstruction::dirtyChanged, this,
            &AeroraSurfaceCoverageComplexItem::_polygonDirtyChanged);
    connect(obstruction->polygon(), &QGCMapPolygon::pathChanged, this,
            &AeroraSurfaceCoverageComplexItem::_pathInputsChanged);
    for (Fact* fact : {obstruction->height(), obstruction->clearance()}) {
        connect(fact, &Fact::valueChanged, this, &AeroraSurfaceCoverageComplexItem::_pathInputsChanged);
    }

    _obstructions.append(obstruction);
    _pathInputsChanged();
}

void AeroraSurfaceCoverageComplexItem::addObstruction()
{
    _appendObstruction(new AeroraSurfaceObstruction(this));
    setEditedObstruction(_obstructions.count() - 1);
    setDirty(true);
}

void AeroraSurfaceCoverageComplexItem::removeObstruction(int index)
{
    if (index < 0 || index >= _obstructions.count()) {
        return;
    }

    // Cleared first so the map stops editing an outline that is about to go, and so the selection does
    // not slide onto the obstruction that takes this index.
    setEditedObstruction(-1);

    QObject* obstruction = _obstructions.removeAt(index);
    if (obstruction) {
        obstruction->disconnect(this);
        obstruction->deleteLater();
    }

    setDirty(true);
    _pathInputsChanged();
}

void AeroraSurfaceCoverageComplexItem::setEditedObstruction(int index)
{
    const int bounded = (index >= 0 && index < _obstructions.count()) ? index : -1;
    if (_editedObstruction == bounded) {
        return;
    }

    _editedObstruction = bounded;
    emit editedObstructionChanged();
}

void AeroraSurfaceCoverageComplexItem::_pathInputsChanged()
{
    emit pathProblemChanged();
    emit readyForSaveStateChanged();
}

VisualMissionItem::ReadyForSaveState AeroraSurfaceCoverageComplexItem::readyForSaveState() const
{
    return pathProblem().isEmpty() ? ReadyForSave : NotReadyForSaveData;
}

QString AeroraSurfaceCoverageComplexItem::pathProblem() const
{
    // Negated so that a NaN is refused as well.
    if (!(_workingDistanceFact.rawValue().toDouble() >= _workingDistanceFact.rawMin().toDouble())) {
        return tr("Set a working distance of at least %1 %2. Any less would fly the aircraft too close to the surface.")
            .arg(_workingDistanceFact.cookedMinString(), _workingDistanceFact.cookedUnits());
    }
    if (_pathCrowdsSurface()) {
        return tr(
            "The flight path comes closer to the surface than the working distance. Simplify the surface "
            "outline or reduce the working distance.");
    }

    for (int i = 0; i < _obstructions.count(); i++) {
        auto* obstruction = _obstructions.value<AeroraSurfaceObstruction*>(i);
        if (!obstruction) {
            continue;
        }

        // Unset values refuse the plan: skipping the obstruction would fly through something the
        // operator marked. Negated so that a NaN is refused as well.
        if (!obstruction->polygon()->isValid() || !(obstruction->height()->rawValue().toDouble() > 0.0) ||
            !(obstruction->clearance()->rawValue().toDouble() > 0.0)) {
            return tr("Obstruction %1 needs an outline, a height and a clearance.").arg(i + 1);
        }
        if (_pathEntersObstruction(obstruction)) {
            return tr("The flight path comes too close to obstruction %1. Change the surface outline, the working "
                      "distance or the altitudes.")
                .arg(i + 1);
        }
    }

    return _travelLegProblem();
}

double AeroraSurfaceCoverageComplexItem::_leastSeparation() const
{
    // The path sits exactly at the working distance, so compare to within half the parameter's own resolution:
    // the coordinate conversions round by far less than that.
    const double resolution = std::pow(10.0, -_workingDistanceFact.decimalPlaces());
    return _workingDistanceFact.rawValue().toDouble() - (resolution / 2.0);
}

bool AeroraSurfaceCoverageComplexItem::_pathCrowdsSurface() const
{
    if (_flightPolygon.count() == 0 || !_surfacePolygon.isValid()) {
        return false;
    }

    // Measured rather than assumed from the offset: offset() leaves the outline unmoved when it fails, and
    // folds the path into the surface at a notch narrower than twice the distance.
    const QGeoCoordinate origin = _surfacePolygon.vertexCoordinate(0);
    const double separation = distanceToPolygon(toLocalMetres(_flightPolygon.coordinateList(), origin),
                                                toLocalMetres(_surfacePolygon.coordinateList(), origin));

    return separation < _leastSeparation();
}

QList<AeroraSurfaceCoverageComplexItem::TravelLeg> AeroraSurfaceCoverageComplexItem::_travelLegs() const
{
    QList<TravelLeg> legs;

    QmlObjectListModel* const visualItems = _missionController->visualItems();
    if (!visualItems) {
        return legs;
    }

    const QGeoCoordinate launch = _missionController->plannedHomePosition();
    const bool climbsVertically = !(_controllerVehicle && _controllerVehicle->fixedWing());

    // Where the aircraft is before each item. Altitudes are above launch.
    QGeoCoordinate position = launch;
    double altitude = 0.0;
    QString place = tr("launch");
    bool airborne = false;

    // Item 0 is the mission settings item, which holds the launch position.
    for (int i = 1; i < visualItems->count(); i++) {
        auto* const item = qobject_cast<VisualMissionItem*>(visualItems->get(i));
        if (!item) {
            continue;
        }

        auto* const simpleItem = qobject_cast<SimpleMissionItem*>(item);
        if (simpleItem && simpleItem->mavCommand() == MAV_CMD_NAV_RETURN_TO_LAUNCH) {
            // The return altitude is the aircraft's own setting. It may climb first and does not descend
            // before it is back over launch, so the altitude it leaves at is the lowest it can fly.
            legs.append({position, launch, altitude, altitude, tr("The return from %1 to launch").arg(place)});
            legs.append({launch, launch, altitude, 0.0, tr("The descent at launch")});
            break;
        }

        const auto* const surfaceItem = qobject_cast<const AeroraSurfaceCoverageComplexItem*>(item);
        if (surfaceItem && surfaceItem->layerCount() <= 0) {
            // Contributes nothing to the mission, so the aircraft flies straight past it.
            continue;
        }

        const bool hasPosition = item->specifiesCoordinate() && !item->isStandaloneCoordinate();
        if (!hasPosition && !item->isTakeoffItem() && !item->specifiesAltitudeOnly()) {
            continue;
        }

        const QGeoCoordinate entry = hasPosition ? item->entryCoordinate() : position;
        if (!entry.isValid()) {
            continue;
        }

        double entryAltitude = item->amslEntryAlt() - launch.altitude();
        double exitAltitude = item->amslExitAlt() - launch.altitude();
        if (surfaceItem) {
            entryAltitude = surfaceItem->_entryAltitudeFact.rawValue().toDouble();
            exitAltitude = surfaceItem->_topPassAltitude();
        } else if (simpleItem && simpleItem->altitudeFrame() == QGroundControlQmlGlobal::AltitudeFrameRelative) {
            // Taken directly: the AMSL altitude of launch is unknown until terrain data arrives.
            entryAltitude = exitAltitude = simpleItem->altitude()->rawValue().toDouble();
        }

        const QString destination = tr("item %1").arg(item->sequenceNumber());
        if (climbsVertically && (item->isTakeoffItem() || !airborne)) {
            legs.append({position, position, altitude, entryAltitude, tr("The climb at %1").arg(place)});
            altitude = entryAltitude;
        }
        legs.append({position, entry, altitude, entryAltitude, tr("The leg from %1 to %2").arg(place, destination)});

        position = hasPosition ? item->exitCoordinate() : position;
        altitude = exitAltitude;
        place = destination;
        airborne = true;
    }

    return legs;
}

QString AeroraSurfaceCoverageComplexItem::_travelLegProblem() const
{
    struct KeepOut
    {
        QList<QGeoCoordinate> outline;
        double clearance;
        double top;
        QString name;
    };

    QList<KeepOut> keepOuts;
    if (_surfacePolygon.isValid()) {
        const double top = _startAltitudeFact.rawValue().toDouble() + _surfaceHeightFact.rawValue().toDouble();
        keepOuts.append({_surfacePolygon.coordinateList(), _leastSeparation(),
                         top + _workingDistanceFact.rawValue().toDouble(), tr("the surface")});
    }
    for (int i = 0; i < _obstructions.count(); i++) {
        if (auto* const obstruction = _obstructions.value<AeroraSurfaceObstruction*>(i)) {
            const double clearance = obstruction->clearance()->rawValue().toDouble();
            keepOuts.append({obstruction->polygon()->coordinateList(), clearance,
                             obstruction->height()->rawValue().toDouble() + clearance,
                             tr("obstruction %1").arg(i + 1)});
        }
    }

    const QList<TravelLeg> legs = _travelLegs();
    for (const KeepOut& keepOut : keepOuts) {
        const QGeoCoordinate origin = keepOut.outline.first();
        const QPolygonF outline = toLocalMetres(keepOut.outline, origin);

        for (const TravelLeg& leg : legs) {
            // How the aircraft changes altitude along a leg is up to its firmware, so the whole leg counts as
            // flown at its lower end. An unknown altitude is NaN, which never counts as clear.
            const bool passesAbove = leg.fromAltitude >= keepOut.top && leg.toAltitude >= keepOut.top;
            if (passesAbove || !leg.from.isValid() || !leg.to.isValid()) {
                continue;
            }

            const QLineF track(toLocalMetres(leg.from, origin), toLocalMetres(leg.to, origin));
            if (distanceToPolygon(track, outline) < keepOut.clearance) {
                return tr("%1 comes too close to %2. Add a waypoint that goes around it, or fly above it.")
                    .arg(leg.description, keepOut.name);
            }
        }
    }

    return QString();
}

bool AeroraSurfaceCoverageComplexItem::_pathEntersObstruction(AeroraSurfaceObstruction* obstruction) const
{
    if (layerCount() <= 0 || _flightPolygon.count() == 0) {
        return false;
    }

    const double clearance = obstruction->clearance()->rawValue().toDouble();
    const double keepOutTop = obstruction->height()->rawValue().toDouble() + clearance;

    const QGeoCoordinate origin = _flightPolygon.vertexCoordinate(0);
    const QPolygonF path = toLocalMetres(_flightPolygon.coordinateList(), origin);
    const QPolygonF outline = toLocalMetres(obstruction->polygon()->coordinateList(), origin);

    // Passes stack upward from startAltitude, so the first pass is the lowest and decides for all.
    const double startAltitude = _startAltitudeFact.rawValue().toDouble();
    if (startAltitude < keepOutTop && distanceToPolygon(path, outline) < clearance) {
        return true;
    }

    // The aircraft also moves vertically at the first vertex, from the entry altitude to the first pass.
    const double lowestAltitude = std::min(startAltitude, _entryAltitudeFact.rawValue().toDouble());
    return lowestAltitude < keepOutTop && distanceToPolygon(QLineF(path[0], path[0]), outline) < clearance;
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

    // The Plan view already refuses to upload an item that is not ready. This covers every other caller.
    const QString problem = pathProblem();
    if (!problem.isEmpty()) {
        qCWarning(AeroraSurfaceCoverageLog) << "no passes emitted:" << problem;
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
