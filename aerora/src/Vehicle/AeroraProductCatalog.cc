#include "AeroraProductCatalog.h"

#include <algorithm>
#include <array>

#include <QtCore/QCoreApplication>
#include <QtCore/QSettings>
#include <QtCore/QVariantMap>

#include "QGCMAVLink.h"
#include "Vehicle.h"

namespace {

struct Airframe
{
    const char* id;    ///< Stored in the settings, so it must not change
    const char* name;  ///< Translated on use
    bool flightCommands;
};

constexpr std::array kAirframes{
    Airframe{"hexacopter", QT_TRANSLATE_NOOP("AeroraProductCatalog", "Hexacopter"), true},
    Airframe{"octocopter", QT_TRANSLATE_NOOP("AeroraProductCatalog", "Octocopter"), true},
    Airframe{"fixedWing", QT_TRANSLATE_NOOP("AeroraProductCatalog", "Fixed wing"), false},
    Airframe{"vtol", QT_TRANSLATE_NOOP("AeroraProductCatalog", "VTOL"), false},
};

const Airframe* findAirframe(const QString& id)
{
    const auto it = std::find_if(kAirframes.cbegin(), kAirframes.cend(),
                                 [&id](const Airframe& airframe) { return id == QLatin1String(airframe.id); });
    return (it != kAirframes.cend()) ? &*it : nullptr;
}

QString displayName(const QString& airframeId)
{
    const Airframe* const airframe = findAirframe(airframeId);
    return airframe ? QCoreApplication::translate("AeroraProductCatalog", airframe->name) : QString();
}

}  // namespace

AeroraProductCatalog::AeroraProductCatalog(QObject* parent)
    : QObject(parent)
{
    _products.append({tr("Aerora Hexacopter"), QStringLiteral("hexacopter"), true, true});
    _products.append({tr("Aerora Octocopter"), QStringLiteral("octocopter"), true, true});
    _load();
}

AeroraProductCatalog::~AeroraProductCatalog() = default;

QVariantList AeroraProductCatalog::products() const
{
    QVariantList list;
    for (const Product& product : _products) {
        list.append(QVariantMap{
            {QStringLiteral("name"), product.name},
            {QStringLiteral("airframe"), product.airframe},
            {QStringLiteral("airframeName"), displayName(product.airframe)},
            {QStringLiteral("tether"), product.tether},
            {QStringLiteral("builtIn"), product.builtIn},
        });
    }
    return list;
}

QVariantList AeroraProductCatalog::airframes() const
{
    QVariantList list;
    for (const Airframe& airframe : kAirframes) {
        const QString id = QString::fromLatin1(airframe.id);
        list.append(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("name"), displayName(id)},
            {QStringLiteral("flightCommands"), airframe.flightCommands},
        });
    }
    return list;
}

QString AeroraProductCatalog::add(const QString& name, const QString& airframe, bool tether)
{
    const QString cleaned = name.simplified();
    if (cleaned.isEmpty()) {
        return tr("Enter a name for the product.");
    }
    if (_contains(cleaned)) {
        return tr("There is already a product called %1.").arg(cleaned);
    }
    if (!findAirframe(airframe)) {
        return tr("Choose an airframe.");
    }

    _products.append({cleaned, airframe, tether, false});
    _save();
    emit productsChanged();

    return QString();
}

void AeroraProductCatalog::remove(const QString& name)
{
    const qsizetype removed =
        _products.removeIf([&name](const Product& product) { return !product.builtIn && (product.name == name); });
    if (removed == 0) {
        return;
    }

    _save();
    emit productsChanged();
}

QString AeroraProductCatalog::airframeName(const Vehicle* vehicle) const
{
    return vehicle ? displayName(airframeFor(vehicle->vehicleType())) : QString();
}

QStringList AeroraProductCatalog::matching(const Vehicle* vehicle) const
{
    return vehicle ? matchingAirframe(airframeFor(vehicle->vehicleType())) : QStringList();
}

QStringList AeroraProductCatalog::matchingAirframe(const QString& airframe) const
{
    QStringList names;
    for (const Product& product : _products) {
        if (product.airframe == airframe) {
            names.append(product.name);
        }
    }
    return names;
}

QString AeroraProductCatalog::airframeFor(MAV_TYPE vehicleType)
{
    if (vehicleType == MAV_TYPE_HEXAROTOR) {
        return QStringLiteral("hexacopter");
    }
    if (vehicleType == MAV_TYPE_OCTOROTOR) {
        return QStringLiteral("octocopter");
    }
    if (QGCMAVLink::isFixedWing(vehicleType)) {
        return QStringLiteral("fixedWing");
    }
    if (QGCMAVLink::isVTOL(vehicleType)) {
        return QStringLiteral("vtol");
    }
    return QString();
}

bool AeroraProductCatalog::_contains(const QString& name) const
{
    return std::any_of(_products.cbegin(), _products.cend(), [&name](const Product& product) {
        return product.name.compare(name, Qt::CaseInsensitive) == 0;
    });
}

void AeroraProductCatalog::_load()
{
    QSettings settings;
    const int count = settings.beginReadArray(QStringLiteral("AeroraProducts"));
    for (int i = 0; i < count; ++i) {
        settings.setArrayIndex(i);
        const QString name = settings.value(QStringLiteral("name")).toString();
        const QString airframe = settings.value(QStringLiteral("airframe")).toString();
        if (!name.isEmpty() && findAirframe(airframe) && !_contains(name)) {
            _products.append({name, airframe, settings.value(QStringLiteral("tether")).toBool(), false});
        }
    }
    settings.endArray();
}

void AeroraProductCatalog::_save() const
{
    QSettings settings;
    settings.remove(QStringLiteral("AeroraProducts"));
    settings.beginWriteArray(QStringLiteral("AeroraProducts"));
    int index = 0;
    for (const Product& product : _products) {
        if (product.builtIn) {
            continue;
        }
        settings.setArrayIndex(index++);
        settings.setValue(QStringLiteral("name"), product.name);
        settings.setValue(QStringLiteral("airframe"), product.airframe);
        settings.setValue(QStringLiteral("tether"), product.tether);
    }
    settings.endArray();
}
