#include "AeroraSurfaceObstruction.h"

#include <QtCore/QJsonObject>

#include "JsonParsing.h"
#include "QGCLoggingCategory.h"

QGC_LOGGING_CATEGORY(AeroraSurfaceObstructionLog, "aerora.mission.obstruction")

AeroraSurfaceObstruction::AeroraSurfaceObstruction(QObject* parent)
    : QObject(parent)
    , _metaDataMap(FactMetaData::createMapFromJsonFile(QString::fromLatin1(jsonMetaDataFile), this))
    , _heightFact(settingsGroup, _metaDataMap[QString::fromLatin1(heightName)])
    , _clearanceFact(settingsGroup, _metaDataMap[QString::fromLatin1(clearanceName)])
{
    connect(&_heightFact, &Fact::valueChanged, this, &AeroraSurfaceObstruction::_setDirty);
    connect(&_clearanceFact, &Fact::valueChanged, this, &AeroraSurfaceObstruction::_setDirty);

    // The polygon carries its own dirty flag. Mirroring it here rather than reading through to it
    // keeps the complex item's dirty tracking to one signal per obstruction.
    connect(&_polygon, &QGCMapPolygon::dirtyChanged, this, [this](bool polygonDirty) {
        if (polygonDirty) {
            setDirty(true);
        }
    });
}

AeroraSurfaceObstruction::~AeroraSurfaceObstruction() = default;

void AeroraSurfaceObstruction::setDirty(bool dirty)
{
    if (_dirty == dirty) {
        return;
    }

    _dirty = dirty;
    if (!dirty) {
        _polygon.setDirty(false);
    }

    emit dirtyChanged(_dirty);
}

void AeroraSurfaceObstruction::save(QJsonObject& obstructionObject)
{
    obstructionObject[QString::fromLatin1(heightName)] = _heightFact.rawValue().toDouble();
    obstructionObject[QString::fromLatin1(clearanceName)] = _clearanceFact.rawValue().toDouble();

    // Same mechanism the surface polygon uses, so an obstruction round-trips through the polygon
    // serialisation already in the plan format rather than a second one.
    _polygon.saveToJson(obstructionObject);
}

bool AeroraSurfaceObstruction::load(const QJsonObject& obstructionObject, QString& errorString)
{
    _polygon.clear();

    // KeyValidateInfo::key is a const char*, so these are the raw constants rather than QStrings.
    const QList<JsonParsing::KeyValidateInfo> keyInfoList = {
        {heightName, QJsonValue::Double, true},
        {clearanceName, QJsonValue::Double, true},
        {QGCMapPolygon::jsonPolygonKey, QJsonValue::Array, true},
    };
    if (!JsonParsing::validateKeys(obstructionObject, keyInfoList, errorString)) {
        return false;
    }

    _heightFact.setRawValue(obstructionObject[QString::fromLatin1(heightName)].toDouble());
    _clearanceFact.setRawValue(obstructionObject[QString::fromLatin1(clearanceName)].toDouble());

    if (!_polygon.loadFromJson(obstructionObject, true /* required */, errorString)) {
        // Cleared rather than left as read: a partially loaded exclusion is a standoff an operator
        // would trust and should not.
        _polygon.clear();
        return false;
    }

    setDirty(false);
    return true;
}
