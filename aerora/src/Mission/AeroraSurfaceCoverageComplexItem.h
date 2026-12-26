#pragma once

#include <cmath>

#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QString>
#include <QtPositioning/QGeoCoordinate>

#include "ComplexMissionItem.h"
#include "QGCMapPolygon.h"
#include "QmlObjectListModel.h"
#include "SettingsFact.h"

class AeroraSurfaceObstruction;

/// \brief The one Aerora complex mission item: coverage of a vertical or inclined surface.
///
/// Serves the product classes upstream genuinely lacks - painting, cleaning, facade inspection and
/// structural fire fighting. The other three mission classes need no Aerora code at all: waypoint
/// missions use SimpleMissionItem, ground area coverage uses SurveyComplexItem, and linear
/// coverage along a path uses CorridorScanComplexItem.
///
/// \section sibling A sibling of StructureScan, not a subclass
///
/// This derives from ComplexMissionItem directly, exactly as upstream StructureScanComplexItem
/// does. That is not a style preference: StructureScanComplexItem declares mapVisualQML,
/// patternName, commandName, commandDescription, abbreviation and load all `final`, sealing them
/// to StructureScanMapVisual.qml, to the name Structure Scan, to the abbreviation S and to the
/// StructureScan plan format. A subclass could carry none of the content DG-MIS settles.
///
/// What is reused is the StructureScan *shape* and not its code: a vertical extent, horizontal
/// passes stacked vertically, an entrance and a bottom altitude, and an interval along each pass.
/// Upstream reached the same conclusion first, deriving StructureScan from ComplexMissionItem
/// rather than from the transect machinery, which is the evidence that a layered vertical pattern
/// does not fit transects.
///
/// \section final Nothing here is final
///
/// Every override is `override` and none is `final`. The reason is the paragraph above: being
/// sealed is what made the nearest relative unusable as a base, and handing the same obstacle to
/// whoever extends this would repeat a defect this class exists because of.
///
/// \section limits Implementable now, unflyable until an applicator ICD exists
///
/// The parameter *set* is settled, and the only limit is the owner's 1 m minimum workingDistance. The
/// metadata resource carries no other min or max and no default, so every numeric parameter starts at
/// zero. A workingDistance of zero is not a usable standoff, and that is deliberate: inventing one would
/// produce a plan that looks flyable and is not. AeroraMissionValidator refuses a plan built on
/// zeros through its GeometryLimits check, which already reports itself unperformable for exactly
/// this reason and starts refusing once the limits arrive.
///
/// \section payload Payload actions are referenced, never commanded
///
/// capabilityRequired is an opaque token resolved by the payload controller. This class defines no
/// payload state and no payload command, so there is no type here that could hold one: the station
/// supervises and firmware actuates.
class AeroraSurfaceCoverageComplexItem : public ComplexMissionItem
{
    Q_OBJECT

public:
    /// \param masterController Plan master controller for the item.
    /// \param flyView          true when created for the Fly View, which is read-only.
    /// \param kmlOrSHPFile     Accepted for signature compatibility with the upstream factory and
    ///                         not read: a worked surface is drawn rather than imported.
    AeroraSurfaceCoverageComplexItem(PlanMasterController* masterController, bool flyView,
                                     const QString& kmlOrSHPFile = QString());
    ~AeroraSurfaceCoverageComplexItem() override;

    Q_PROPERTY(QGCMapPolygon* surfacePolygon READ surfacePolygon CONSTANT)
    Q_PROPERTY(QGCMapPolygon* flightPolygon READ flightPolygon CONSTANT)
    Q_PROPERTY(QmlObjectListModel* obstructions READ obstructions CONSTANT)
    Q_PROPERTY(QString pathProblem READ pathProblem NOTIFY pathProblemChanged)
    Q_PROPERTY(int editedObstruction READ editedObstruction WRITE setEditedObstruction NOTIFY editedObstructionChanged)

    Q_PROPERTY(Fact* workingDistance READ workingDistance CONSTANT)
    Q_PROPERTY(Fact* passInterval READ passInterval CONSTANT)
    Q_PROPERTY(Fact* actionInterval READ actionInterval CONSTANT)
    Q_PROPERTY(Fact* surfaceHeight READ surfaceHeight CONSTANT)
    Q_PROPERTY(Fact* startAltitude READ startAltitude CONSTANT)
    Q_PROPERTY(Fact* entryAltitude READ entryAltitude CONSTANT)
    Q_PROPERTY(Fact* passSpeed READ passSpeed CONSTANT)
    Q_PROPERTY(Fact* passDirection READ passDirection CONSTANT)
    Q_PROPERTY(Fact* capabilityRequired READ capabilityRequired CONSTANT)

    /// The worked surface: a ground footprint extruded vertically by surfaceHeight.
    QGCMapPolygon* surfacePolygon() { return &_surfacePolygon; }

    /// The standoff path the aircraft flies. Read-only for display: it is derived from surfacePolygon.
    QGCMapPolygon* flightPolygon() { return &_flightPolygon; }

    /// Zero or more exclusions, each carrying its own height and clearance.
    ///
    /// A list rather than a flag because the product range needs several per surface, and because
    /// clearance is per obstruction: a cable tray and a window ledge do not warrant the same
    /// standoff.
    QmlObjectListModel* obstructions() { return &_obstructions; }

    /// Why the path is not flyable, or an empty string when it is.
    ///
    /// Non-empty when no working distance is set, when any flown segment comes closer to the surface than
    /// that distance, when an obstruction is missing its outline, height or clearance, or when any flown
    /// segment enters an obstruction's keep-out volume: its outline grown by its clearance, from launch
    /// altitude up to its height plus its clearance.
    ///
    /// Travel legs are held to the same volumes, and to the surface grown by the working distance: every leg
    /// between items of the plan, the climb from launch and the return to it. The path is refused and not
    /// rerouted. Not checked: the inside of other complex items, legs created by a DO_JUMP, and any return
    /// the aircraft starts by itself.
    [[nodiscard]] QString pathProblem() const;

    /// Index of the obstruction whose outline is being edited on the map, or -1 for the surface itself.
    [[nodiscard]] int editedObstruction() const { return _editedObstruction; }

    void setEditedObstruction(int index);

    /// Adds an empty obstruction and selects it for map editing. It blocks the plan until specified.
    Q_INVOKABLE void addObstruction();
    Q_INVOKABLE void removeObstruction(int index);

    Fact* workingDistance() { return &_workingDistanceFact; }

    Fact* passInterval() { return &_passIntervalFact; }

    Fact* actionInterval() { return &_actionIntervalFact; }

    Fact* surfaceHeight() { return &_surfaceHeightFact; }

    Fact* startAltitude() { return &_startAltitudeFact; }

    Fact* entryAltitude() { return &_entryAltitudeFact; }

    Fact* passSpeed() { return &_passSpeedFact; }

    Fact* passDirection() { return &_passDirectionFact; }

    Fact* capabilityRequired() { return &_capabilityRequiredFact; }

    // Overrides from ComplexMissionItem
    QString patternName() const override { return tr(canonicalName); }

    double minAMSLAltitude() const override;
    double maxAMSLAltitude() const override;
    double complexDistance() const override;
    bool load(const QJsonObject& complexObject, int sequenceNumber, QString& errorString) override;
    double greatestDistanceTo(const QGeoCoordinate& other) const override;

    // Overrides from VisualMissionItem
    ReadyForSaveState readyForSaveState() const override;

    bool dirty() const override { return _dirty; }

    bool isSimpleItem() const override { return false; }

    bool isStandaloneCoordinate() const override { return false; }

    bool specifiesCoordinate() const override { return true; }

    bool specifiesAltitudeOnly() const override { return false; }

    QString commandDescription() const override { return tr(canonicalName); }

    QString commandName() const override { return tr(canonicalName); }

    QString abbreviation() const override { return tr("SC"); }

    QGeoCoordinate coordinate() const override;
    QGeoCoordinate entryCoordinate() const override;
    QGeoCoordinate exitCoordinate() const override;
    double editableAlt() const override;
    double amslEntryAlt() const override;
    double amslExitAlt() const override;

    int sequenceNumber() const override { return _sequenceNumber; }

    double specifiedFlightSpeed() override;
    double specifiedGimbalYaw() override;
    double specifiedGimbalPitch() override;

    bool exitCoordinateSameAsEntry() const override { return false; }

    void setDirty(bool dirty) override;
    void setCoordinate(const QGeoCoordinate& coordinate) override;
    void setSequenceNumber(int sequenceNumber) override;
    int lastSequenceNumber() const override;
    void save(QJsonArray& missionItems) override;
    void appendMissionItems(QList<MissionItem*>& items, QObject* missionItemParent) override;
    void applyNewAltitude(double newAltitude) override;
    double additionalTimeDelay() const override;

    /// Both visual seams return a fully qualified qrc: URL, and both are implemented here.
    ///
    /// The URL must be fully qualified. Upstream returns bare filenames, which resolve relative to
    /// the document holding the Loader and work only because upstream visuals sit beside their
    /// loaders. An Aerora visual lives under qrc:/qml/Aerora/Controls/, so a bare filename would
    /// resolve against src/PlanView/ and find nothing.
    QString mapVisualQML() const override;

    /// \return The GeoMap-native visual, which no base class supplies.
    ///
    /// Recorded as an obligation because its absence is silent: GeoMapMissionItems.qml guards on a
    /// non-empty string, so an item without one is invisible with no error of any kind. Every
    /// upstream coverage pattern inherits the empty default, and two map engines exist, selected by
    /// flyViewSettings.useGeoMapEngine with a reboot to switch - so an item missing this works for
    /// one operator and is invisible to another.
    QString geoMapVisualQML() const override;

    /// Number of stacked passes, derived from `surfaceHeight` and `passInterval`.
    ///
    /// Returns zero when either is zero, which is their issued state: no limit is settled for any
    /// parameter, so an unconfigured item reports no passes rather than dividing by zero or
    /// inventing one. Exposed to QML so the editor can say the plan has no passes rather than
    /// presenting zeros as a configuration.
    Q_PROPERTY(int layerCount READ layerCount NOTIFY layerCountChanged)

    [[nodiscard]] int layerCount() const;

    /// Operator-visible pattern name, and what complexMissionItemNames() reports.
    static constexpr const char* canonicalName = QT_TR_NOOP("Surface Coverage");

    /// The plan-file type key, permanent from the first saved plan.
    ///
    /// createComplexMissionItem() returns nullptr for an unrecognised type and logs a warning, so
    /// changing this key silently orphans every saved plan: the operator sees a plan that loads
    /// without its pattern and no error saying why. The Aerora prefix is what keeps it from
    /// colliding with a present or future upstream pattern.
    static constexpr const char* jsonComplexItemTypeValue = "AeroraSurfaceCoverage";

    /// Plan-file schema version for this item's object.
    ///
    /// A class constant rather than one local to the implementation, so it sits with the plan-file
    /// key it versions and carries a qualified name in the Gate_Register's contract surface.
    /// Bumped only on a breaking change to the keys `save()` writes: `load()` refuses a version it
    /// does not know, because a plan that loads with the wrong shape is worse than one that
    /// refuses.
    static constexpr int planFileVersion = 1;

    static constexpr const char* settingsGroup = "AeroraSurfaceCoverage";

    static constexpr const char* workingDistanceName = "WorkingDistance";
    static constexpr const char* passIntervalName = "PassInterval";
    static constexpr const char* actionIntervalName = "ActionInterval";
    static constexpr const char* surfaceHeightName = "SurfaceHeight";
    static constexpr const char* startAltitudeName = "StartAltitude";
    static constexpr const char* entryAltitudeName = "EntryAltitude";
    static constexpr const char* passSpeedName = "PassSpeed";
    static constexpr const char* passDirectionName = "PassDirection";
    static constexpr const char* capabilityRequiredName = "CapabilityRequired";

signals:
    void layerCountChanged();
    void pathProblemChanged();
    void editedObstructionChanged();

private slots:
    void _setDirty();
    void _polygonDirtyChanged(bool dirty);

    /// Rebuilds the standoff path from the worked surface offset by `workingDistance`.
    void _rebuildFlightPolygon();

    void _updateLastSequenceNumber();

    void _pathInputsChanged();

private:
    /// One straight flight outside the surface passes. Altitudes are above launch, NaN when unknown.
    struct TravelLeg
    {
        QGeoCoordinate from;
        QGeoCoordinate to;
        double fromAltitude;
        double toAltitude;
        QString description;
    };

    /// Every leg the plan flies between its items, from the climb at launch to the return there.
    [[nodiscard]] QList<TravelLeg> _travelLegs() const;

    /// Why a travel leg is not flyable past this surface, or an empty string when all are.
    [[nodiscard]] QString _travelLegProblem() const;

    /// The working distance less the rounding a path flown exactly at it may show.
    [[nodiscard]] double _leastSeparation() const;

    /// Altitude of the topmost pass, or `startAltitude` when no pass is configured.
    [[nodiscard]] double _topPassAltitude() const;

    /// Takes ownership of \a obstruction and follows its edits.
    void _appendObstruction(AeroraSurfaceObstruction* obstruction);

    void _clearObstructions();

    /// Whether any flown segment comes closer to the surface than the working distance.
    [[nodiscard]] bool _pathCrowdsSurface() const;

    /// Whether any flown segment enters \a obstruction's keep-out volume.
    [[nodiscard]] bool _pathEntersObstruction(AeroraSurfaceObstruction* obstruction) const;

    QMap<QString, FactMetaData*> _metaDataMap;

    int _sequenceNumber = 0;
    bool _dirty = false;

    QGCMapPolygon _surfacePolygon;

    /// The flown path: `_surfacePolygon` offset outward by `workingDistance`. Held separately so the
    /// operator edits the asset outline and the aircraft flies the standoff, which are not the same
    /// polygon. StructureScan separates them for the same reason.
    QGCMapPolygon _flightPolygon;

    QmlObjectListModel _obstructions;
    int _editedObstruction = -1;

    SettingsFact _workingDistanceFact;
    SettingsFact _passIntervalFact;
    SettingsFact _actionIntervalFact;
    SettingsFact _surfaceHeightFact;
    SettingsFact _startAltitudeFact;
    SettingsFact _entryAltitudeFact;
    SettingsFact _passSpeedFact;
    SettingsFact _passDirectionFact;
    SettingsFact _capabilityRequiredFact;

    static constexpr const char* _jsonSurfacePolygonKey = "surfacePolygon";
    static constexpr const char* _jsonObstructionsKey = "obstructions";
};
