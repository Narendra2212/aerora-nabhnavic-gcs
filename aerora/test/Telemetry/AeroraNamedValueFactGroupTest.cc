#include "AeroraNamedValueFactGroupTest.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>

#include <QtCore/QByteArray>
#include <QtTest/QTest>

#include "AeroraFreshness.h"
#include "AeroraNamedValueFactGroup.h"
#include "AeroraStateValue.h"
#include "AeroraTelemetryState.h"
#include "Fact.h"
#include "MAVLinkLib.h"
#include "ManualScheduler.h"

namespace {

using namespace std::chrono_literals;

constexpr uint8_t kSystemId = 1;
constexpr uint8_t kComponentId = MAV_COMP_ID_AUTOPILOT1;

/// Unterminated when the key fills the field, exactly as it travels.
std::array<char, 10> wireName(const char* key)
{
    std::array<char, 10> name{};
    const QByteArray bytes(key);
    std::copy_n(bytes.cbegin(), std::min<qsizetype>(bytes.size(), name.size()), name.begin());
    return name;
}

mavlink_message_t floatReport(const char* key, float value)
{
    mavlink_message_t message{};
    (void) mavlink_msg_named_value_float_pack(kSystemId, kComponentId, &message, 0, wireName(key).data(), value);
    return message;
}

mavlink_message_t intReport(const char* key, int32_t value)
{
    mavlink_message_t message{};
    (void) mavlink_msg_named_value_int_pack(kSystemId, kComponentId, &message, 0, wireName(key).data(), value);
    return message;
}

/// Both groups on one clock, with a freshness threshold so no reading is left unevaluated.
struct Groups
{
    Groups()
    {
        scheduler.advanceBy(1s);
        freshness.setThreshold(QString::fromLatin1(AeroraNamedValueFactGroup::kSystemFreshnessClass), 10s);
    }

    void receive(const mavlink_message_t& message)
    {
        payload->handleMessage(nullptr, message);
        power->handleMessage(nullptr, message);
    }

    [[nodiscard]] AeroraStateValue* value(const QString& factName) const
    {
        AeroraStateValue* const found = payload->stateValue(factName);
        return found ? found : power->stateValue(factName);
    }

    [[nodiscard]] QList<AeroraStateValue*> values() const { return payload->stateValues() + power->stateValues(); }

    ManualScheduler scheduler;
    QObject owner;
    AeroraFreshness freshness{&scheduler};
    AeroraNamedValueFactGroup* payload = AeroraNamedValueFactGroup::createPayloadGroup(&freshness, &owner);
    AeroraNamedValueFactGroup* power = AeroraNamedValueFactGroup::createPowerGroup(&freshness, &owner);
};

}  // namespace

void AeroraNamedValueFactGroupTest::_everyValueStartsUnreported()
{
    const Groups groups;

    QCOMPARE(groups.values().size(), 7);
    for (const AeroraStateValue* const value : groups.values()) {
        QCOMPARE(value->stateClass(), AeroraTelemetryState::Unknown);
        QVERIFY2(std::isnan(value->fact()->rawValue().toDouble()), qPrintable(value->name()));
    }
    QVERIFY(!groups.payload->telemetryAvailable());
    QVERIFY(!groups.power->telemetryAvailable());
}

void AeroraNamedValueFactGroupTest::_eachValueIsReadFromItsWireKey_data()
{
    QTest::addColumn<QString>("factName");
    QTest::addColumn<QByteArray>("wireKey");
    QTest::addColumn<bool>("isInt");
    QTest::addColumn<double>("sent");

    // The keys are the contract with the firmware, so they are spelled out rather than read from the source.
    QTest::newRow("paint") << "paintRemainingVolume" << QByteArray("aePntRem") << false << 12.5;
    QTest::newRow("flow") << "sprayRate" << QByteArray("aeSprayRt") << false << 4.25;
    QTest::newRow("pump") << "sprayPumpCommand" << QByteArray("aeSprayPmp") << false << 0.5;
    QTest::newRow("spray") << "sprayEnabled" << QByteArray("aeSprayEn") << true << 1.0;
    QTest::newRow("gate") << "sprayGateState" << QByteArray("aeSprayGt") << true << 3.0;
    QTest::newRow("stop") << "payloadEmergencyStop" << QByteArray("aePldEStop") << true << 1.0;
    QTest::newRow("tether") << "tetherMode" << QByteArray("aeTethMode") << true << -2.0;
}

void AeroraNamedValueFactGroupTest::_eachValueIsReadFromItsWireKey()
{
    QFETCH(QString, factName);
    QFETCH(QByteArray, wireKey);
    QFETCH(bool, isInt);
    QFETCH(double, sent);

    Groups groups;
    groups.receive(isInt ? intReport(wireKey.constData(), static_cast<int32_t>(sent))
                         : floatReport(wireKey.constData(), static_cast<float>(sent)));

    for (const AeroraStateValue* const value : groups.values()) {
        const bool reported = (value->name() == factName);
        QCOMPARE(value->isObserved(), reported);
        if (reported) {
            QCOMPARE(value->fact()->rawValue().toDouble(), sent);
            QCOMPARE(value->stateClass(), AeroraTelemetryState::Reported);
        }
    }
}

void AeroraNamedValueFactGroupTest::_otherValuesAreIgnored_data()
{
    QTest::addColumn<QByteArray>("wireKey");
    QTest::addColumn<bool>("isInt");

    QTest::newRow("another component's debug value") << QByteArray("vibration") << false;
    QTest::newRow("different case") << QByteArray("aesprayrt") << false;
    QTest::newRow("key cut short") << QByteArray("aePldESto") << true;
    QTest::newRow("float key in an integer message") << QByteArray("aeSprayRt") << true;
    QTest::newRow("integer key in a float message") << QByteArray("aePldEStop") << false;
    QTest::newRow("empty key") << QByteArray("") << true;
}

void AeroraNamedValueFactGroupTest::_otherValuesAreIgnored()
{
    QFETCH(QByteArray, wireKey);
    QFETCH(bool, isInt);

    Groups groups;
    groups.receive(isInt ? intReport(wireKey.constData(), 1) : floatReport(wireKey.constData(), 1.0f));

    for (const AeroraStateValue* const value : groups.values()) {
        QVERIFY2(!value->isObserved(), qPrintable(value->name()));
    }
}

void AeroraNamedValueFactGroupTest::_aReportOfNoReadingWithdrawsTheValue()
{
    Groups groups;
    AeroraStateValue* const paint = groups.value(QStringLiteral("paintRemainingVolume"));
    QVERIFY(paint);

    groups.receive(floatReport("aePntRem", 8.0f));
    QCOMPARE(paint->stateClass(), AeroraTelemetryState::Reported);

    groups.receive(floatReport("aePntRem", std::numeric_limits<float>::quiet_NaN()));
    QCOMPARE(paint->stateClass(), AeroraTelemetryState::Unknown);
    QVERIFY(std::isnan(paint->fact()->rawValue().toDouble()));
}

void AeroraNamedValueFactGroupTest::_aValueGoesStaleAndRecovers()
{
    Groups groups;
    AeroraStateValue* const stop = groups.value(QStringLiteral("payloadEmergencyStop"));
    QVERIFY(stop);

    groups.receive(intReport("aePldEStop", 0));
    groups.scheduler.advanceBy(11s);
    QCOMPARE(stop->stateClass(), AeroraTelemetryState::Stale);

    // The same value again is a new report, not a repeat to drop.
    groups.receive(intReport("aePldEStop", 0));
    QCOMPARE(stop->stateClass(), AeroraTelemetryState::Reported);
}

void AeroraNamedValueFactGroupTest::_unitsComeFromTheRecord()
{
    const Groups groups;

    QCOMPARE(groups.value(QStringLiteral("paintRemainingVolume"))->fact()->rawUnits(), QStringLiteral("L"));
    QCOMPARE(groups.value(QStringLiteral("sprayRate"))->fact()->rawUnits(), QStringLiteral("ml/s"));
}

UT_REGISTER_TEST(AeroraNamedValueFactGroupTest, TestLabel::Unit)
