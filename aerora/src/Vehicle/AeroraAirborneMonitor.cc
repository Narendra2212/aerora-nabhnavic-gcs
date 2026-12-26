#include "AeroraAirborneMonitor.h"

#include <cstdlib>

#include "MAVLinkLib.h"

namespace {

constexpr int32_t kAirborneAltitudeMm = 1000;

}  // namespace

std::optional<bool> AeroraAirborneMonitor::observe(const mavlink_message_t& message)
{
    // Decoded whole: the single-field getters read past a MAVLink 2 payload trimmed of its trailing zeros.
    switch (message.msgid) {
        case MAVLINK_MSG_ID_EXTENDED_SYS_STATE: {
            mavlink_extended_sys_state_t state{};
            mavlink_msg_extended_sys_state_decode(&message, &state);
            if (state.landed_state != MAV_LANDED_STATE_UNDEFINED) {
                _landedStateReported = true;
            }
            break;
        }
        case MAVLINK_MSG_ID_HEARTBEAT: {
            mavlink_heartbeat_t heartbeat{};
            mavlink_msg_heartbeat_decode(&message, &heartbeat);
            _armed = (heartbeat.base_mode & MAV_MODE_FLAG_SAFETY_ARMED) != 0;
            if (!_armed) {
                _airborne = false;
            }
            break;
        }
        case MAVLINK_MSG_ID_GLOBAL_POSITION_INT: {
            mavlink_global_position_int_t position{};
            mavlink_msg_global_position_int_decode(&message, &position);
            if (_armed && (std::abs(position.relative_alt) > kAirborneAltitudeMm)) {
                _airborne = true;
            }
            break;
        }
        default:
            break;
    }

    return _landedStateReported ? std::nullopt : std::optional<bool>(_airborne);
}
