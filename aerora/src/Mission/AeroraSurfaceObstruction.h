#pragma once

#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtCore/QString>

#include "QGCMapPolygon.h"
#include "SettingsFact.h"

class QJsonObject;

/// \brief One exclusion inside a worked surface: a polygon with its own height and clearance.
///
/// `DG-MIS` settles the shape: "an obstruction is zero or more polygons, each with a height and a
/// clearance, held as a first-class list rather than a flag because the product range needs several
/// per surface and because clearance is per obstruction." A cable tray and a window ledge do not
/// warrant the same standoff, so the clearance belongs to the obstruction and not to the surface.
///
/// \section notqml Deliberately not a QML-registered type
///
/// QML reaches these through the `obstructions` `QmlObjectListModel` on the complex item, which
/// hands out `QObject *`, and `Q_PROPERTY` resolves on a plain `QObject` without any registration.
/// Declaring `QML_ELEMENT` would add a root-reachable Aerora type for no gain and oblige a matching
/// entry in `AeroraUiSafetyTest::auditedTypes()`, which `D-UI-07` records as a list that has
/// already been missed twice.
///
/// \section limits No limit on either value, like every other parameter in this item
///
/// The metadata resource carries units and decimal places and no min, max or default, so both
/// values start at zero. A clearance of zero is not a usable standoff and that is the point: every
/// limit here is an operating limit of the applicator working envelope, which no issued document
/// supplies yet, and inventing one would produce a plan that looks flyable and is not
/// (`P7-NOINV-002`).
class AeroraSurfaceObstruction : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QGCMapPolygon* polygon READ polygon CONSTANT)
    Q_PROPERTY(Fact* height READ height CONSTANT)
    Q_PROPERTY(Fact* clearance READ clearance CONSTANT)
    Q_PROPERTY(bool dirty READ dirty WRITE setDirty NOTIFY dirtyChanged)

public:
    explicit AeroraSurfaceObstruction(QObject* parent = nullptr);
    ~AeroraSurfaceObstruction() override;

    AeroraSurfaceObstruction(const AeroraSurfaceObstruction&) = delete;
    AeroraSurfaceObstruction& operator=(const AeroraSurfaceObstruction&) = delete;

    QGCMapPolygon* polygon() { return &_polygon; }

    Fact* height() { return &_heightFact; }

    Fact* clearance() { return &_clearanceFact; }

    [[nodiscard]] bool dirty() const { return _dirty; }

    void setDirty(bool dirty);

    /// Writes this obstruction as one object of the complex item's `obstructions` array.
    ///
    /// Not const, because `QGCMapPolygon::saveToJson()` is not: upstream's polygon updates its own
    /// centre and dirty state while serialising. `StructureScanComplexItem::save()` is non-const
    /// for the same reason.
    void save(QJsonObject& obstructionObject);

    /// Reads one object of that array. Returns false and sets \a errorString on a malformed entry,
    /// leaving the polygon cleared rather than half-loaded.
    [[nodiscard]] bool load(const QJsonObject& obstructionObject, QString& errorString);

    /// Shared with the complex item: both read their metadata from the one settings group, so the
    /// units an operator sees on an obstruction come from the same place as the surface's.
    static constexpr const char* settingsGroup = "AeroraSurfaceCoverage";
    static constexpr const char* jsonMetaDataFile = ":/json/AeroraSurfaceCoverage.SettingsGroup.json";

    static constexpr const char* heightName = "ObstructionHeight";
    static constexpr const char* clearanceName = "ObstructionClearance";

signals:
    void dirtyChanged(bool dirty);

private:
    void _setDirty() { setDirty(true); }

    QMap<QString, FactMetaData*> _metaDataMap;

    QGCMapPolygon _polygon;
    SettingsFact _heightFact;
    SettingsFact _clearanceFact;

    bool _dirty = false;
};
