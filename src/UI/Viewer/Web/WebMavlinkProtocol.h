#ifndef OPENKAI_UI_VIEWER_WEB_WEB_MAVLINK_PROTOCOL_H
#define OPENKAI_UI_VIEWER_WEB_WEB_MAVLINK_PROTOCOL_H

#include "../../../DataObject/d_MavlinkStream.h"

#include <cstdint>

namespace kai::webmavlink
{
	inline constexpr const char *kProtocol = "openkai.mavlink";
	inline constexpr int kVersion = 1;
	inline constexpr const char *kEndpoint = "/stream/mavlink";

	// All numbers use SI units except degrees for geography and degrees heading.
	// Host receive timestamps determine freshness; missing messages are JSON null.
	json hello(const json &scene, uint64_t staleAfterMs);
	json telemetry(d_MavlinkStream &stream, uint64_t sequence, uint64_t nowNs,
		uint64_t unixTimeMs, uint64_t staleAfterMs);
}
#endif
