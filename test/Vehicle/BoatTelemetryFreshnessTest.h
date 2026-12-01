#pragma once

#include "UnitTest.h"

class Vehicle;
struct __mavlink_message;

class BoatTelemetryFreshnessTest : public UnitTest
{
    Q_OBJECT

private slots:
    void init() override;
    void _independentExpiry_data();
    void _independentExpiry();
    void _sourcePriorityAndRecovery();
    void _positionFallbackAndInvalidFix();
    void _wrongSourceAndSessionReset();
    void _timerExpiresWithoutNewPackets();
    void _statusLayout_data();
    void _statusLayout();
    void _navigationDisplay_data();
    void _navigationDisplay();

private:
    void _deliver(Vehicle& vehicle, __mavlink_message& message);
    void _populate(Vehicle& vehicle);
};
