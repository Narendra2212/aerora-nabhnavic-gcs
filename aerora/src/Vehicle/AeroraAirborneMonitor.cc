#include "AeroraAirborneMonitor.h"

#include <cstdlib>

#include "MAVLinkLib.h"

namespace {

constexpr int32_t kAirborneAltitudeMm = 1000;

}  // namespace

std::optional<bool> AeroraAirborneMonitor::observe(const mavlink_message_t& message)
{
    switch (message.msgid) {
        case MAVLINK_MSG_ID_EXTENDED_SYS_STATE:
            if (mavlink_msg_extended_sys_state_get_landed_state(&message) != MAV_LANDED_STATE_UNDEFINED) {
                _landedStateReported = true;
            }
            break;
        case MAVLINK_MSG_ID_HEARTBEAT:
            _armed = (mavlink_msg_heartbeat_get_base_mode(&message) & MAV_MODE_FLAG_SAFETY_ARMED) != 0;
            if (!_armed) {
                _airborne = false;
            }
            break;
        case MAVLINK_MSG_ID_GLOBAL_POSITION_INT:
            if (_armed &&
                (std::abs(mavlink_msg_global_position_int_get_relative_alt(&message)) > kAirborneAltitudeMm)) {
                _airborne = true;
            }
            break;
        default:
            break;
    }

    return _landedStateReported ? std::nullopt : std::optional<bool>(_airborne);
}
