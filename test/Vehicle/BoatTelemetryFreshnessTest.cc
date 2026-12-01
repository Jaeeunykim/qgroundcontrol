#include "BoatTelemetryFreshnessTest.h"

#include <QtCore/QRegularExpression>
#include <QtCore/qscopeguard.h>
#include <QtQml/QQmlComponent>
#include <QtQml/QQmlEngine>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <memory>

#include "FlyViewSettings.h"
#include "MAVLinkLib.h"
#include "SettingsManager.h"
#include "Vehicle.h"
#include "VehicleGPSFactGroup.h"
#include "development/mavlink_msg_gnss_integrity.h"

UT_REGISTER_TEST(BoatTelemetryFreshnessTest, TestLabel::Unit, TestLabel::Vehicle)

void BoatTelemetryFreshnessTest::init()
{
    UnitTest::init();
    ignoreLogMessage("qt.qpa.fonts", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Populating font family aliases")));
}

void BoatTelemetryFreshnessTest::_deliver(Vehicle& vehicle, mavlink_message_t& message)
{
    vehicle.VehicleFactGroup::handleMessage(&vehicle, message);
    vehicle.gpsFactGroup()->handleMessage(&vehicle, message);
    vehicle.gps2FactGroup()->handleMessage(&vehicle, message);
    if (message.msgid == MAVLINK_MSG_ID_GLOBAL_POSITION_INT) {
        vehicle._handleGlobalPositionInt(message);
    } else if (message.msgid == MAVLINK_MSG_ID_GPS_RAW_INT) {
        vehicle._handleGpsRawInt(message);
    }
}

void BoatTelemetryFreshnessTest::_populate(Vehicle& vehicle)
{
    // The offline fixture loads parameters for component 1 but has not received a heartbeat yet.
    vehicle._compID = static_cast<uint8_t>(vehicle.defaultComponentId());
    mavlink_message_t message{};
    mavlink_attitude_t attitude{};
    attitude.yaw = qDegreesToRadians(90.0F);
    mavlink_msg_attitude_encode(vehicle.id(), vehicle.compId(), &message, &attitude);
    _deliver(vehicle, message);
    mavlink_vfr_hud_t speed{};
    speed.groundspeed = 3;
    mavlink_msg_vfr_hud_encode(vehicle.id(), vehicle.compId(), &message, &speed);
    _deliver(vehicle, message);
    mavlink_global_position_int_t position{};
    position.lat = 371885000;
    position.lon = 1266485000;
    mavlink_msg_global_position_int_encode(vehicle.id(), vehicle.compId(), &message, &position);
    _deliver(vehicle, message);
    QVERIFY2(vehicle.coordinate().isValid(), "Packet fixture must provide a controller position.");
    vehicle._homePosition = QGeoCoordinate(37.18, 126.64);
    vehicle._updateDistanceHeadingHome();
    mavlink_gps_raw_int_t gps{};
    gps.fix_type = GPS_FIX_TYPE_3D_FIX;
    gps.lat = position.lat;
    gps.lon = position.lon;
    gps.cog = 4500;
    gps.satellites_visible = 10;
    mavlink_msg_gps_raw_int_encode(vehicle.id(), vehicle.compId(), &message, &gps);
    _deliver(vehicle, message);
    mavlink_gps2_raw_t gps2{};
    gps2.fix_type = GPS_FIX_TYPE_3D_FIX;
    gps2.cog = 27000;
    gps2.satellites_visible = 8;
    mavlink_msg_gps2_raw_encode(vehicle.id(), vehicle.compId(), &message, &gps2);
    _deliver(vehicle, message);
    mavlink_nav_controller_output_t navigation{};
    navigation.wp_dist = 42;
    mavlink_msg_nav_controller_output_encode(vehicle.id(), vehicle.compId(), &message, &navigation);
    _deliver(vehicle, message);
}

void BoatTelemetryFreshnessTest::_independentExpiry_data()
{
    QTest::addColumn<int>("firmware");
    QTest::addColumn<int>("type");
    for (const auto firmware : {MAV_AUTOPILOT_PX4, MAV_AUTOPILOT_ARDUPILOTMEGA}) {
        for (const auto type : {MAV_TYPE_SURFACE_BOAT, MAV_TYPE_GROUND_ROVER, MAV_TYPE_QUADROTOR, MAV_TYPE_FIXED_WING,
                                MAV_TYPE_VTOL_TILTROTOR}) {
            const auto name = QStringLiteral("fw%1-type%2").arg(firmware).arg(type).toLatin1();
            QTest::newRow(name.constData()) << static_cast<int>(firmware) << static_cast<int>(type);
        }
    }
}

void BoatTelemetryFreshnessTest::_independentExpiry()
{
    QFETCH(int, firmware);
    QFETCH(int, type);
    Vehicle vehicle(static_cast<MAV_AUTOPILOT>(firmware), static_cast<MAV_TYPE>(type));
    QVERIFY(vehicle.staleBoatTelemetry().isEmpty());
    QVERIFY(!vehicle._boatTelemetryTimer.isActive());
    _populate(vehicle);
    auto* gps = vehicle.gpsFactGroup();
    auto* gps2 = vehicle.gps2FactGroup();
    const auto coordinate = vehicle.coordinate();
    const auto now = vehicle._boatTelemetryClock.elapsed();
    vehicle._expireBoatTelemetry(now + 2100);
    if (vehicle.boat()) {
        QVERIFY(qIsNaN(vehicle.heading()->rawValue().toDouble()));
        QCOMPARE(vehicle.staleBoatTelemetry().size(), 1);
    } else {
        QCOMPARE(vehicle.heading()->rawValue().toDouble(), 90.0);
    }
    QCOMPARE(vehicle.groundSpeed()->rawValue().toDouble(), 3.0);
    QCOMPARE(gps->getFact(QStringLiteral("courseOverGround"))->rawValue().toDouble(), 45.0);
    vehicle._expireBoatTelemetry(now + 3100);
    if (vehicle.boat()) {
        QVERIFY(qIsNaN(vehicle.groundSpeed()->rawValue().toDouble()));
        QVERIFY(qIsNaN(vehicle.distanceToHome()->rawValue().toDouble()));
        QVERIFY(qIsNaN(vehicle.timeToHome()->rawValue().toDouble()));
        QCOMPARE(vehicle.staleBoatTelemetry().size(), 3);
    }
    QCOMPARE(vehicle.distanceToNextWP()->rawValue().toDouble(), 42.0);
    vehicle._expireBoatTelemetry(now + 5100);
    QCOMPARE(vehicle.coordinate(), coordinate);
    QVERIFY(!vehicle._boatTelemetryTimer.isActive());
    if (vehicle.boat()) {
        QCOMPARE(vehicle.staleBoatTelemetry().size(), 6);
        QVERIFY(qIsNaN(vehicle.distanceToNextWP()->rawValue().toDouble()));
        for (FactGroup* group : {gps, gps2}) {
            QVERIFY(qIsNaN(group->getFact(QStringLiteral("courseOverGround"))->rawValue().toDouble()));
            QCOMPARE(group->getFact(QStringLiteral("lock"))->rawValue().toInt(), 0);
        }
        // Home changes cannot make a cached map position look current again.
        vehicle._homePosition = QGeoCoordinate(37.1, 126.6);
        vehicle._updateDistanceHeadingHome();
        QVERIFY(qIsNaN(vehicle.distanceToHome()->rawValue().toDouble()));
    } else {
        QVERIFY(vehicle.staleBoatTelemetry().isEmpty());
        QCOMPARE(vehicle.groundSpeed()->rawValue().toDouble(), 3.0);
        QCOMPARE(vehicle.distanceToNextWP()->rawValue().toDouble(), 42.0);
        QCOMPARE(gps->getFact(QStringLiteral("courseOverGround"))->rawValue().toDouble(), 45.0);
    }
    _populate(vehicle);
    QVERIFY(vehicle.staleBoatTelemetry().isEmpty());
    QCOMPARE(vehicle.heading()->rawValue().toDouble(), 90.0);
    QVERIFY(qIsFinite(vehicle.distanceToHome()->rawValue().toDouble()));
}

void BoatTelemetryFreshnessTest::_sourcePriorityAndRecovery()
{
    Vehicle vehicle(MAV_AUTOPILOT_PX4, MAV_TYPE_SURFACE_BOAT);
    mavlink_message_t message{};
    mavlink_attitude_quaternion_t quaternion{};
    quaternion.q1 = 1;
    mavlink_msg_attitude_quaternion_encode(vehicle.id(), vehicle.compId(), &message, &quaternion);
    _deliver(vehicle, message);
    const auto received = vehicle._boatTelemetryReceived.front();
    mavlink_attitude_t euler{};
    euler.yaw = qDegreesToRadians(90.0F);
    mavlink_msg_attitude_encode(vehicle.id(), vehicle.compId(), &message, &euler);
    _deliver(vehicle, message);
    QCOMPARE(vehicle.heading()->rawValue().toDouble(), 0.0);
    QCOMPARE(vehicle._boatTelemetryReceived.front(), received);
    vehicle._expireBoatTelemetry(received + 1999);
    QCOMPARE(vehicle.heading()->rawValue().toDouble(), 0.0);
    vehicle._expireBoatTelemetry(received + 2000);
    QVERIFY(qIsNaN(vehicle.heading()->rawValue().toDouble()));
    _deliver(vehicle, message);
    QCOMPARE(vehicle.heading()->rawValue().toDouble(), 90.0);
    QVERIFY(vehicle.staleBoatTelemetry().isEmpty());
    euler.yaw = 0;
    mavlink_msg_attitude_encode(vehicle.id(), vehicle.compId(), &message, &euler);
    _deliver(vehicle, message);
    QCOMPARE(vehicle.heading()->rawValue().toDouble(), 0.0);
}

void BoatTelemetryFreshnessTest::_positionFallbackAndInvalidFix()
{
    Vehicle vehicle(MAV_AUTOPILOT_PX4, MAV_TYPE_SURFACE_BOAT);
    _populate(vehicle);
    const auto coordinate = vehicle.coordinate();
    vehicle._expireBoatTelemetry(vehicle._boatTelemetryClock.elapsed() + 3100);
    mavlink_message_t message{};
    mavlink_gps_raw_int_t gps{};
    gps.fix_type = GPS_FIX_TYPE_3D_FIX;
    gps.lat = 371885000;
    gps.lon = 1266485000;
    mavlink_msg_gps_raw_int_encode(vehicle.id(), vehicle.compId(), &message, &gps);
    _deliver(vehicle, message);
    QCOMPARE(vehicle.coordinate(), coordinate);
    QVERIFY(qIsFinite(vehicle.distanceToHome()->rawValue().toDouble()));
    gps.fix_type = GPS_FIX_TYPE_NO_FIX;
    mavlink_msg_gps_raw_int_encode(vehicle.id(), vehicle.compId(), &message, &gps);
    _deliver(vehicle, message);
    QCOMPARE(vehicle.coordinate(), coordinate);
    QVERIFY(qIsNaN(vehicle.distanceToHome()->rawValue().toDouble()));
    gps.fix_type = 255;
    mavlink_msg_gps_raw_int_encode(vehicle.id(), vehicle.compId(), &message, &gps);
    _deliver(vehicle, message);
    QVERIFY(qIsNaN(vehicle.distanceToHome()->rawValue().toDouble()));
}

void BoatTelemetryFreshnessTest::_wrongSourceAndSessionReset()
{
    Vehicle boat(MAV_AUTOPILOT_PX4, MAV_TYPE_SURFACE_BOAT);
    Vehicle otherBoat(MAV_AUTOPILOT_PX4, MAV_TYPE_SURFACE_BOAT);
    _populate(boat);
    boat._expireBoatTelemetry(boat._boatTelemetryClock.elapsed() + 5100);
    const auto stale = boat.staleBoatTelemetry();
    mavlink_message_t message{};
    mavlink_vfr_hud_t hud{};
    hud.groundspeed = 10;
    mavlink_msg_vfr_hud_encode(boat.id(), MAV_COMP_ID_ONBOARD_COMPUTER, &message, &hud);
    _deliver(boat, message);
    QVERIFY(qIsNaN(boat.groundSpeed()->rawValue().toDouble()));
    QCOMPARE(boat.staleBoatTelemetry(), stale);
    mavlink_gps_raw_int_t gps{};
    gps.fix_type = GPS_FIX_TYPE_3D_FIX;
    gps.lat = 371885000;
    gps.lon = 1266485000;
    mavlink_msg_gps_raw_int_encode(static_cast<uint8_t>(boat.id() + 1), boat.compId(), &message, &gps);
    _deliver(boat, message);
    QVERIFY(qIsNaN(boat.distanceToHome()->rawValue().toDouble()));
    QCOMPARE(boat.staleBoatTelemetry(), stale);
    _populate(otherBoat);
    QCOMPARE(boat.staleBoatTelemetry(), stale);
    boat._resetBoatTelemetry();
    QVERIFY(boat.staleBoatTelemetry().isEmpty());
    QVERIFY(!boat._boatTelemetryTimer.isActive());
    QVERIFY(qIsNaN(boat.groundSpeed()->rawValue().toDouble()));
    for (Fact* fact : {boat.roll(), boat.pitch(), boat.heading(), boat.rollRate(), boat.pitchRate(), boat.yawRate()}) {
        QVERIFY(qIsNaN(fact->rawValue().toDouble()));
    }
    _populate(boat);
    QVERIFY(boat._boatTelemetryTimer.isActive());
    mavlink_gnss_integrity_t integrity{};
    integrity.spoofing_state = 1;
    mavlink_msg_gnss_integrity_encode(boat.id(), MAV_COMP_ID_ONBOARD_COMPUTER, &message, &integrity);
    _deliver(boat, message);
    QCOMPARE(boat.gpsFactGroup()->getFact(QStringLiteral("spoofingState"))->rawValue().toInt(), 1);
    mavlink_high_latency2_t highLatency{};
    highLatency.latitude = 371900000;
    highLatency.longitude = 1266000000;
    highLatency.eph = 10;
    highLatency.epv = 20;
    mavlink_msg_high_latency2_encode(boat.id(), boat.compId(), &message, &highLatency);
    _deliver(boat, message);
    boat._expireBoatTelemetry(boat._boatTelemetryClock.elapsed() + 5100);
    // Expiring raw GPS must not erase newer fields from an independent source.
    QCOMPARE(boat.gpsFactGroup()->getFact(QStringLiteral("lat"))->rawValue().toDouble(), 37.19);
    QCOMPARE(boat.gpsFactGroup()->getFact(QStringLiteral("hdop"))->rawValue().toDouble(), 1.0);
    QCOMPARE(boat.gpsFactGroup()->getFact(QStringLiteral("spoofingState"))->rawValue().toInt(), 1);
    QVERIFY(qIsNaN(boat.gpsFactGroup()->getFact(QStringLiteral("courseOverGround"))->rawValue().toDouble()));
}

void BoatTelemetryFreshnessTest::_timerExpiresWithoutNewPackets()
{
    Vehicle vehicle(MAV_AUTOPILOT_PX4, MAV_TYPE_SURFACE_BOAT);
    mavlink_attitude_t attitude{};
    mavlink_message_t message{};
    mavlink_msg_attitude_encode(vehicle.id(), vehicle.compId(), &message, &attitude);
    _deliver(vehicle, message);
    QCOMPARE(vehicle.heading()->rawValue().toDouble(), 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(qIsNaN(vehicle.heading()->rawValue().toDouble()), 3500);
    QCOMPARE(vehicle.staleBoatTelemetry().size(), 1);
    QVERIFY(!vehicle._boatTelemetryTimer.isActive());
}

void BoatTelemetryFreshnessTest::_statusLayout_data()
{
    QTest::addColumn<int>("width");
    QTest::newRow("portrait") << 240;
    QTest::newRow("landscape") << 480;
    QTest::newRow("desktop") << 1000;
}

void BoatTelemetryFreshnessTest::_statusLayout()
{
    QFETCH(int, width);
    Vehicle vehicle(MAV_AUTOPILOT_PX4, MAV_TYPE_SURFACE_BOAT);
    _populate(vehicle);
    vehicle._expireBoatTelemetry(vehicle._boatTelemetryClock.elapsed() + 5100);
    QQuickWindow window;
    window.resize(width, 480);
    QQmlEngine engine;
    engine.addImportPath(QStringLiteral("qrc:/qml"));
    QQmlComponent component(&engine, QUrl(QStringLiteral("qrc:/qml/QGroundControl/FlyView/BoatTelemetryStatus.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> root(component.createWithInitialProperties(
        {{QStringLiteral("vehicle"), QVariant::fromValue(&vehicle)}, {QStringLiteral("maximumWidth"), width}}));
    QVERIFY2(root != nullptr, qPrintable(component.errorString()));
    auto* item = qobject_cast<QQuickItem*>(root.get());
    QVERIFY(item != nullptr);
    item->setParentItem(window.contentItem());
    window.show();
    QVERIFY(item->isVisible());
    QVERIFY(item->width() <= width);
    auto* label = item->findChild<QQuickItem*>(QStringLiteral("boatTelemetryWarning"));
    QVERIFY(label != nullptr);
    QVERIFY(label->width() > 0 && label->x() + label->width() <= item->width());
    QVERIFY(label->y() + label->height() <= item->height());
    QVERIFY(label->property("text").toString().contains(vehicle.staleBoatTelemetry().first()));
    Vehicle rover(MAV_AUTOPILOT_PX4, MAV_TYPE_GROUND_ROVER);
    root->setProperty("vehicle", QVariant::fromValue(&rover));
    QVERIFY(!item->isVisible());
    root->setProperty("vehicle", QVariant::fromValue(&vehicle));
    QVERIFY(item->isVisible());
    _populate(vehicle);
    QVERIFY(!item->isVisible());
    root->setProperty("vehicle", QVariant::fromValue<QObject*>(nullptr));
    QVERIFY(!item->isVisible());
}

void BoatTelemetryFreshnessTest::_navigationDisplay_data()
{
    _independentExpiry_data();
}

void BoatTelemetryFreshnessTest::_navigationDisplay()
{
    QFETCH(int, firmware);
    QFETCH(int, type);
    Vehicle vehicle(static_cast<MAV_AUTOPILOT>(firmware), static_cast<MAV_TYPE>(type));
    _populate(vehicle);
    // Rendering setup is outside the receive-clock assertions tested above.
    vehicle._boatTelemetryTimer.stop();
    auto* settings = SettingsManager::instance()->flyViewSettings();
    const auto additional = settings->showAdditionalIndicatorsCompass()->rawValue();
    const auto lock = settings->lockNoseUpCompass()->rawValue();
    const auto restore = qScopeGuard([&]() {
        settings->showAdditionalIndicatorsCompass()->setRawValue(additional);
        settings->lockNoseUpCompass()->setRawValue(lock);
    });
    settings->showAdditionalIndicatorsCompass()->setRawValue(true);
    settings->lockNoseUpCompass()->setRawValue(true);
    QQmlEngine engine;
    engine.addImportPath(QStringLiteral("qrc:/qml"));
    QQmlComponent compassComponent(
        &engine, QUrl(QStringLiteral("qrc:/qml/QGroundControl/FlightMap/Widgets/QGCCompassWidget.qml")));
    QVERIFY2(compassComponent.isReady(), qPrintable(compassComponent.errorString()));
    std::unique_ptr<QObject> compass(
        compassComponent.createWithInitialProperties({{QStringLiteral("vehicle"), QVariant::fromValue(&vehicle)}}));
    QVERIFY2(compass != nullptr, qPrintable(compassComponent.errorString()));
    auto* pointer = compass->findChild<QQuickItem*>(QStringLiteral("compassHeadingPointer"));
    auto* course = compass->findChild<QQuickItem*>(QStringLiteral("compassCoursePointer"));
    auto* label = compass->findChild<QQuickItem*>(QStringLiteral("compassHeadingText"));
    auto* rotation = compass->findChild<QQuickItem*>(QStringLiteral("compassRotation"));
    QVERIFY(pointer && course && label && rotation);
    QVERIFY(pointer->isVisible());
    QVERIFY(course->isVisible());
    QCOMPARE(label->property("text").toString(), QStringLiteral("90°"));
    QQmlComponent mapComponent(&engine,
                               QUrl(QStringLiteral("qrc:/qml/QGroundControl/FlightMap/MapItems/VehicleMapItem.qml")));
    QVERIFY2(mapComponent.isReady(), qPrintable(mapComponent.errorString()));
    std::unique_ptr<QObject> mapMarker(mapComponent.createWithInitialProperties(
        {{QStringLiteral("vehicle"), QVariant::fromValue(&vehicle)},
         {QStringLiteral("coordinate"), QVariant::fromValue(vehicle.coordinate())},
         {QStringLiteral("map"), QVariantMap{{QStringLiteral("isSatelliteMap"), true}}}}));
    QVERIFY2(mapMarker != nullptr, qPrintable(mapComponent.errorString()));
    QVERIFY(!mapMarker->property("_boatHeadingUnavailable").toBool());
    vehicle._expireBoatTelemetry(vehicle._boatTelemetryClock.elapsed() + 2100);
    if (vehicle.boat()) {
        QVERIFY(!pointer->isVisible());
        QVERIFY(!course->isVisible());
        // A north-up course remains meaningful even without a current vessel heading.
        settings->lockNoseUpCompass()->setRawValue(false);
        QVERIFY(course->isVisible());
        QVERIFY(!pointer->isVisible());
        settings->lockNoseUpCompass()->setRawValue(true);
        QVERIFY(!course->isVisible());
    }
    vehicle._expireBoatTelemetry(vehicle._boatTelemetryClock.elapsed() + 5100);
    if (vehicle.boat()) {
        QVERIFY(!pointer->isVisible());
        QVERIFY(!course->isVisible());
        QVERIFY(qIsFinite(rotation->rotation()));
        QCOMPARE(label->property("text").toString(), QStringLiteral("—"));
        QTRY_VERIFY_WITH_TIMEOUT(mapMarker->property("_boatHeadingUnavailable").toBool(), TestTimeout::mediumMs());
    } else {
        QVERIFY(pointer->isVisible());
        QVERIFY(course->isVisible());
        QCOMPARE(label->property("text").toString(), QStringLiteral("90°"));
        QVERIFY(!mapMarker->property("_boatHeadingUnavailable").toBool());
    }
    _populate(vehicle);
    QVERIFY(pointer->isVisible());
    QVERIFY(course->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!mapMarker->property("_boatHeadingUnavailable").toBool(), TestTimeout::mediumMs());
    compass->setProperty("vehicle", QVariant::fromValue<QObject*>(nullptr));
    mapMarker->setProperty("vehicle", QVariant::fromValue<QObject*>(nullptr));
    QVERIFY(!mapMarker->property("_boatHeadingUnavailable").toBool());
}
