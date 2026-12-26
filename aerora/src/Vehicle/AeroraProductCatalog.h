#pragma once

#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariantList>
#include <QtQmlIntegration/QtQmlIntegration>

#include "MAVLinkLib.h"

class Vehicle;

/// \brief The products this station knows: the ones it ships with and the ones the operator added.
///
/// A product is a name, an airframe and whether it can fly on the tether. It is a station-side record, kept in
/// the application settings, that lets the operator check a connected aircraft against what they expect. It is
/// never sent to an aircraft, grants no capability and enables no control: those come from the aircraft, and
/// from `AeroraProductProfile` for behaviour that has to be built.
class AeroraProductCatalog : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(AeroraProducts)
    QML_SINGLETON

    Q_MOC_INCLUDE("Vehicle.h")

    /// One map per product: `name`, `airframe` (an id from `airframes`), `airframeName`, `tether`, `builtIn`.
    Q_PROPERTY(QVariantList products READ products NOTIFY productsChanged)

    /// One map per supported airframe: `id`, `name`, and `flightCommands`, false where the station cannot send
    /// take off, land and the other flight commands yet.
    Q_PROPERTY(QVariantList airframes READ airframes CONSTANT)

public:
    explicit AeroraProductCatalog(QObject* parent = nullptr);
    ~AeroraProductCatalog() override;

    [[nodiscard]] QVariantList products() const;
    [[nodiscard]] QVariantList airframes() const;

    /// Adds and saves a product.
    /// \return Why it was not added, for the operator, or an empty string when it was.
    Q_INVOKABLE QString add(const QString& name, const QString& airframe, bool tether);

    /// Removes a product the operator added. A built-in one stays.
    Q_INVOKABLE void remove(const QString& name);

    /// \return The operator's name for the aircraft's reported airframe, or an empty string when the station
    ///         supports none like it.
    Q_INVOKABLE QString airframeName(const Vehicle* vehicle) const;

    /// \return The names of the products with the aircraft's reported airframe.
    Q_INVOKABLE QStringList matching(const Vehicle* vehicle) const;

    /// \return The airframe id for a reported vehicle type, or an empty string.
    [[nodiscard]] static QString airframeFor(MAV_TYPE vehicleType);

    [[nodiscard]] QStringList matchingAirframe(const QString& airframe) const;

signals:
    void productsChanged();

private:
    struct Product
    {
        QString name;
        QString airframe;
        bool tether = false;
        bool builtIn = false;
    };

    void _load();
    void _save() const;
    [[nodiscard]] bool _contains(const QString& name) const;

    QList<Product> _products;
};
