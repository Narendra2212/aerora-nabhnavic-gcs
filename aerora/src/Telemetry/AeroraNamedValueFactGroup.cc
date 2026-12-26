#include "AeroraNamedValueFactGroup.h"

#include <cmath>
#include <limits>

#include "AeroraFreshness.h"
#include "AeroraStateValue.h"
#include "Fact.h"
#include "MAVLinkLib.h"

AeroraNamedValueFactGroup::AeroraNamedValueFactGroup(const QString& metaDataFile, const QList<Definition>& definitions,
                                                     AeroraFreshness* freshness, QObject* parent)
    : AeroraFactGroupBase(metaDataFile, QString::fromLatin1(kSystemFreshnessClass), freshness, parent)
{
    for (const Definition& definition : definitions) {
        Fact* const fact = new Fact(0, QString::fromLatin1(definition.factName), FactMetaData::valueTypeDouble, this);
        AeroraStateValue* const value = _addStateFact(fact, AeroraTelemetryState::KindReported);
        fact->setRawValue(std::numeric_limits<double>::quiet_NaN());
        _wireKeyToEntry.insert(QByteArray(definition.wireKey), Entry{definition.carrier, value});
    }
}

AeroraNamedValueFactGroup::~AeroraNamedValueFactGroup() = default;

AeroraNamedValueFactGroup* AeroraNamedValueFactGroup::createPayloadGroup(AeroraFreshness* freshness, QObject* parent)
{
    return new AeroraNamedValueFactGroup(QStringLiteral(":/json/AeroraPayloadFact.json"),
                                         {
                                             {"aePntRem", "paintRemainingVolume", Carrier::Float},
                                             {"aeSprayRt", "sprayRate", Carrier::Float},
                                             {"aeSprayPmp", "sprayPumpCommand", Carrier::Float},
                                             {"aeSprayEn", "sprayEnabled", Carrier::Int},
                                             {"aeSprayGt", "sprayGateState", Carrier::Int},
                                             {"aePldEStop", "payloadEmergencyStop", Carrier::Int},
                                         },
                                         freshness, parent);
}

AeroraNamedValueFactGroup* AeroraNamedValueFactGroup::createPowerGroup(AeroraFreshness* freshness, QObject* parent)
{
    return new AeroraNamedValueFactGroup(QStringLiteral(":/json/AeroraPowerFact.json"),
                                         {
                                             {"aeTethMode", "tetherMode", Carrier::Int},
                                         },
                                         freshness, parent);
}

void AeroraNamedValueFactGroup::_handleAeroraMessage(Vehicle* vehicle, const mavlink_message_t& message)
{
    Q_UNUSED(vehicle);

    switch (message.msgid) {
        case MAVLINK_MSG_ID_NAMED_VALUE_FLOAT: {
            mavlink_named_value_float_t report{};
            mavlink_msg_named_value_float_decode(&message, &report);
            _apply(Carrier::Float, report.name, sizeof(report.name), static_cast<double>(report.value), message);
            break;
        }
        case MAVLINK_MSG_ID_NAMED_VALUE_INT: {
            mavlink_named_value_int_t report{};
            mavlink_msg_named_value_int_decode(&message, &report);
            _apply(Carrier::Int, report.name, sizeof(report.name), static_cast<double>(report.value), message);
            break;
        }
        default:
            break;
    }
}

void AeroraNamedValueFactGroup::_apply(Carrier carrier, const char* name, qsizetype nameCapacity, double value,
                                       const mavlink_message_t& message)
{
    // A ten-byte key fills the field, leaving no terminator.
    const QByteArray wireKey(name, static_cast<qsizetype>(qstrnlen(name, static_cast<size_t>(nameCapacity))));

    const auto it = _wireKeyToEntry.constFind(wireKey);
    if ((it == _wireKeyToEntry.constEnd()) || (it->carrier != carrier) || !it->value) {
        return;
    }

    AeroraStateValue* const stateValue = it->value;
    if (!std::isfinite(value)) {
        // The aircraft says it has no reading, so the previous one must not stay on screen.
        stateValue->clearObservation();
        stateValue->fact()->setRawValue(std::numeric_limits<double>::quiet_NaN());
        return;
    }

    _recordObservation(stateValue, message, _stampNowUs());
    stateValue->fact()->setRawValue(value);
    _setTelemetryAvailable(true);
}
