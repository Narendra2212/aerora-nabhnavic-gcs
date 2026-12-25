#pragma once

#include "BaseClasses/VehicleTest.h"

/// \brief Asserts that `AeroraDualPowerConfiguration` follows parameter values the vehicle reports after its
/// parameters first loaded, so the tether panel cannot keep showing a superseded configuration.
class AeroraDualPowerParameterTest : public VehicleTest
{
    Q_OBJECT

public:
    explicit AeroraDualPowerParameterTest(QObject* parent = nullptr)
        : VehicleTest(parent)
    {
        setWaitForParameters(true);
    }

protected slots:
    void init() override;

private slots:
    void _aValueReportedAfterTheInitialLoadIsFollowed_data();
    void _aValueReportedAfterTheInitialLoadIsFollowed();

private:
    void _reportParameter(const char* name, float value);
};
