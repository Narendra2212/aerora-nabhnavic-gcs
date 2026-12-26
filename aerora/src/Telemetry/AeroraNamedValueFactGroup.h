#pragma once

#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtCore/QString>

#include "AeroraFactGroupBase.h"

/// \brief Facts the aircraft reports as `NAMED_VALUE_FLOAT` and `NAMED_VALUE_INT`.
///
/// The accepted `DG-TLM` dialect record settles the fact names, units, message and ten-byte wire key of
/// every value here. The wire key is the only thing that identifies a value, so it must match byte for byte
/// and arrive in the message the record names; anything else is another component's debug value and is ignored.
///
/// Every fact is stored as a double, integers included, so that a value never reported reads as NaN in the
/// value picker and the telemetry record. An integer fact would start at 0, which for the emergency stop
/// means "Inactive". A 32-bit integer fits a double exactly. The metadata carries no enumeration for the same
/// reason: Fact adds a new "Unknown" entry on every read of a value outside the list, and NaN always is.
class AeroraNamedValueFactGroup : public AeroraFactGroupBase
{
    Q_OBJECT

public:
    enum class Carrier
    {
        Float,  ///< NAMED_VALUE_FLOAT
        Int,    ///< NAMED_VALUE_INT
    };

    struct Definition
    {
        const char* wireKey;
        const char* factName;
        Carrier carrier;
    };

    static constexpr const char* kPayloadGroupName = "aeroraPayload";
    static constexpr const char* kPowerGroupName = "aeroraPower";

    /// The class the dialect record gives every value here.
    static constexpr const char* kSystemFreshnessClass = "System";

    AeroraNamedValueFactGroup(const QString& metaDataFile, const QList<Definition>& definitions,
                              AeroraFreshness* freshness, QObject* parent = nullptr);
    ~AeroraNamedValueFactGroup() override;

    [[nodiscard]] static AeroraNamedValueFactGroup* createPayloadGroup(AeroraFreshness* freshness, QObject* parent);
    [[nodiscard]] static AeroraNamedValueFactGroup* createPowerGroup(AeroraFreshness* freshness, QObject* parent);

protected:
    void _handleAeroraMessage(Vehicle* vehicle, const mavlink_message_t& message) override;

private:
    void _apply(Carrier carrier, const char* name, qsizetype nameCapacity, double value,
                const mavlink_message_t& message);

    struct Entry
    {
        Carrier carrier;
        AeroraStateValue* value;
    };

    QHash<QByteArray, Entry> _wireKeyToEntry;
};
