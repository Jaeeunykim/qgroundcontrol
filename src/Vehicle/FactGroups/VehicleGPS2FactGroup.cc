#include "VehicleGPS2FactGroup.h"
#include "Vehicle.h"
#include "QGCGeo.h"
#include "development/mavlink_msg_gnss_integrity.h"

#include <QtPositioning/QGeoCoordinate>

void VehicleGPS2FactGroup::handleMessage(Vehicle *vehicle, const mavlink_message_t &message)
{
    if (message.msgid == MAVLINK_MSG_ID_GPS2_RAW && vehicle != nullptr && vehicle->boat() &&
        (message.sysid != vehicle->id() || message.compid != vehicle->compId())) {
        return;
    }
    switch (message.msgid) {
    case MAVLINK_MSG_ID_GPS2_RAW:
        _handleGps2Raw(message, vehicle);
        if (vehicle != nullptr) {
            vehicle->recordBoatTelemetry(message.msgid);
        }
        break;
    case MAVLINK_MSG_ID_GNSS_INTEGRITY:
        _handleGnssIntegrity(message);
        break;
    default:
        break;
    }
}

void VehicleGPS2FactGroup::_handleGps2Raw(const mavlink_message_t &message, const Vehicle* vehicle)
{
    _positionFromRawGps = true;
    _dilutionFromRawGps = true;
    mavlink_gps2_raw_t gps2Raw{};
    mavlink_msg_gps2_raw_decode(&message, &gps2Raw);

    lat()->setRawValue(gps2Raw.lat * 1e-7);
    lon()->setRawValue(gps2Raw.lon * 1e-7);
    mgrs()->setRawValue(QGCGeo::convertGeoToMGRS(QGeoCoordinate(gps2Raw.lat * 1e-7, gps2Raw.lon * 1e-7)));
    count()->setRawValue((gps2Raw.satellites_visible == 255) ? 0 : gps2Raw.satellites_visible);
    hdop()->setRawValue((gps2Raw.eph == UINT16_MAX) ? qQNaN() : (gps2Raw.eph / 100.0));
    vdop()->setRawValue((gps2Raw.epv == UINT16_MAX) ? qQNaN() : (gps2Raw.epv / 100.0));
    _setCourseOverGround(gps2Raw.cog, gps2Raw.fix_type, vehicle);
    yaw()->setRawValue((gps2Raw.yaw == UINT16_MAX) ? qQNaN() : (gps2Raw.yaw / 100.0));
    lock()->setRawValue(gps2Raw.fix_type);

    _setTelemetryAvailable(true);
}
