#pragma once

#include <optional>

#include "MAVLinkMessageType.h"

/// Decides whether one aircraft is airborne when its firmware does not report a landed state.
///
/// QGroundControl learns this from `EXTENDED_SYS_STATE`, which is not in the Aerora firmware's documented
/// message set. Without it an aircraft in flight would read as landed: Return and Pause would stay hidden,
/// and Disarm would be offered in the air.
///
/// An armed aircraft that has moved more than 1 m from its home altitude is taken as airborne, and stays so
/// until it is disarmed. Altitude alone cannot show a landing, because a surface may be above or below home.
/// Once the aircraft reports a landed state, that report is used and this class decides nothing more.
class AeroraAirborneMonitor
{
public:
    /// @return the airborne state to apply, or nullopt when the aircraft reports its own
    [[nodiscard]] std::optional<bool> observe(const mavlink_message_t& message);

private:
    bool _landedStateReported = false;
    bool _armed = false;
    bool _airborne = false;
};
