#include "WebMavlinkProtocol.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace kai::webmavlink
{
	namespace
	{
		json envelope(const char *type)
		{
			return {{"protocol", kProtocol}, {"version", kVersion}, {"type", type}};
		}

		json age(uint64_t timestamp, uint64_t now, uint64_t staleAfterMs)
		{
			const uint64_t ms = now > timestamp ? (now - timestamp) / 1000000 : 0;
			return {{"ageMs", ms}, {"stale", ms >= staleAfterMs}};
		}

		json finite(double value)
		{
			return std::isfinite(value) ? json(value) : json(nullptr);
		}

		json percent(int value)
		{
			return value >= 0 && value <= 100 ? json(value) : json(nullptr);
		}

		bool coordinates(int32_t lat, int32_t lon)
		{
			return lat >= -900000000 && lat <= 900000000 && lon >= -1800000000 && lon <= 1800000000;
		}
	}

	json hello(const json &scene, uint64_t staleAfterMs)
	{
		json result = envelope("hello");
		result["readOnly"] = true;
		result["config"] = scene;
		result["config"]["staleAfterMs"] = staleAfterMs;
		return result;
	}

	json telemetry(d_MavlinkStream &stream, uint64_t sequence, uint64_t nowNs,
		uint64_t unixTimeMs, uint64_t staleAfterMs)
	{
		json result = envelope("telemetry");
		result["sequence"] = sequence;
		result["timeMs"] = unixTimeMs;
		result["connected"] = false;
		for (const char *field : {"heartbeat", "position", "attitude", "battery", "gps", "system",
		                          "home", "statusText"})
		{
			result[field] = nullptr;
		}

		uint64_t timestamp = 0;
		mavlink_heartbeat_t heartbeat{};
		if (stream.snapshot<MavHeartbeat>(heartbeat, timestamp))
		{
			json message = age(timestamp, nowNs, staleAfterMs);
			message["armed"] = (heartbeat.base_mode & MAV_MODE_FLAG_SAFETY_ARMED) != 0;
			message["baseMode"] = heartbeat.base_mode;
			message["customMode"] = heartbeat.custom_mode;
			message["systemStatus"] = heartbeat.system_status;
			message["vehicleType"] = heartbeat.type;
			message["autopilot"] = heartbeat.autopilot;
			result["connected"] = !message["stale"].get<bool>();
			result["heartbeat"] = std::move(message);
		}

		mavlink_global_position_int_t position{};
		if (stream.snapshot<MavGlobalPositionINT>(position, timestamp))
		{
			json message = age(timestamp, nowNs, staleAfterMs);
			message["valid"] = coordinates(position.lat, position.lon);
			message["latitudeDeg"] = position.lat * 1e-7;
			message["longitudeDeg"] = position.lon * 1e-7;
			message["altitudeMslM"] = position.alt * 0.001;
			message["relativeAltitudeM"] = position.relative_alt * 0.001;
			message["velocityNedMps"] = {position.vx * 0.01, position.vy * 0.01,
			                             position.vz * 0.01};
			message["groundSpeedMps"] =
			    std::hypot(static_cast<double>(position.vx), static_cast<double>(position.vy)) *
			    0.01;
			message["headingDeg"] =
			    position.hdg <= 35999 ? json(position.hdg * 0.01) : json(nullptr);
			result["position"] = std::move(message);
		}

		mavlink_attitude_t euler{};
		mavlink_attitude_quaternion_t quaternion{};
		uint64_t eulerTime = 0;
		uint64_t quaternionTime = 0;
		const bool hasEuler = stream.snapshot<MavAttitude>(euler, eulerTime);
		const bool hasQuaternion =
		    stream.snapshot<MavAttitudeQuaternion>(quaternion, quaternionTime);
		const double norm = std::sqrt(
		    static_cast<double>(quaternion.q1) * quaternion.q1 +
		                              static_cast<double>(quaternion.q2) * quaternion.q2 +
		    static_cast<double>(quaternion.q3) * quaternion.q3 +
		                              static_cast<double>(quaternion.q4) * quaternion.q4);
		const bool validQuaternion = hasQuaternion && std::isfinite(norm) && norm > 1e-9;
		const bool validEuler = hasEuler && std::isfinite(euler.roll) &&
		                        std::isfinite(euler.pitch) && std::isfinite(euler.yaw);
		if (hasEuler || hasQuaternion)
		{
			// Prefer the newest usable attitude; bad quaternions do not hide valid Euler data.
			const bool useQuaternion =
			    validQuaternion && (!validEuler || quaternionTime >= eulerTime);
			const bool valid = useQuaternion || validEuler;
			const uint64_t stamp = useQuaternion || !hasEuler ? quaternionTime : eulerTime;
			json message = age(stamp, nowNs, staleAfterMs);
			message["valid"] = valid;
			message["source"] = useQuaternion ? "ATTITUDE_QUATERNION" : "ATTITUDE";
			double quatW = 1;
			double quatX = 0;
			double quatY = 0;
			double quatZ = 0;
			double roll = 0;
			double pitch = 0;
			double yaw = 0;
			if (useQuaternion)
			{
				quatW = quaternion.q1 / norm;
				quatX = quaternion.q2 / norm;
				quatY = quaternion.q3 / norm;
				quatZ = quaternion.q4 / norm;
				roll = std::atan2(2 * (quatW * quatX + quatY * quatZ),
				                  1 - 2 * (quatX * quatX + quatY * quatY));
				pitch = std::asin(std::clamp(2 * (quatW * quatY - quatZ * quatX), -1.0, 1.0));
				yaw = std::atan2(2 * (quatW * quatZ + quatX * quatY),
				                 1 - 2 * (quatY * quatY + quatZ * quatZ));
			}
			else if (validEuler)
			{
				roll = euler.roll;
				pitch = euler.pitch;
				yaw = euler.yaw;
				const double cr = std::cos(roll / 2);
				const double sr = std::sin(roll / 2);
				const double cp = std::cos(pitch / 2);
				const double sp = std::sin(pitch / 2);
				const double cy = std::cos(yaw / 2);
				const double sy = std::sin(yaw / 2);
				quatW = cr * cp * cy + sr * sp * sy;
				quatX = sr * cp * cy - cr * sp * sy;
				quatY = cr * sp * cy + sr * cp * sy;
				quatZ = cr * cp * sy - sr * sp * cy;
			}
			message["rollRad"] = valid ? json(roll) : json(nullptr);
			message["pitchRad"] = valid ? json(pitch) : json(nullptr);
			message["yawRad"] = valid ? json(yaw) : json(nullptr);
			message["quaternionWxyz"] =
			    valid ? json::array({quatW, quatX, quatY, quatZ}) : json(nullptr);
			message["angularVelocityRadS"] =
			    useQuaternion
			        ? json::array({finite(quaternion.rollspeed), finite(quaternion.pitchspeed),
			                       finite(quaternion.yawspeed)})
			        :
				json::array({finite(euler.rollspeed), finite(euler.pitchspeed),
			                       finite(euler.yawspeed)});
			result["attitude"] = std::move(message);
		}

		mavlink_sys_status_t system{};
		if (stream.snapshot<MavSysStatus>(system, timestamp))
		{
			json message = age(timestamp, nowNs, staleAfterMs);
			message["voltageV"] = system.voltage_battery != UINT16_MAX
			                    ? json(system.voltage_battery * 0.001)
			                    : json(nullptr);
			message["currentA"] =
			    system.current_battery != -1 ? json(system.current_battery * 0.01) : json(nullptr);
			message["remainingPct"] = percent(system.battery_remaining);
			message["loadPct"] = system.load <= 1000 ? json(system.load * 0.1) : json(nullptr);
			result["system"] = message;
			message.erase("loadPct");
			message["source"] = "SYS_STATUS";
			message["temperatureC"] = message["consumedMah"] = message["id"] = nullptr;
			result["battery"] = std::move(message);
		}
		mavlink_battery_status_t battery{};
		if (stream.snapshot<MavBatteryStatus>(battery, timestamp) &&
		    (result["battery"].is_null() || timestamp + staleAfterMs * 1000000 > nowNs ||
		     result["battery"]["stale"].get<bool>()))
		{
			json message = age(timestamp, nowNs, staleAfterMs);
			uint32_t voltage = 0;
			bool hasVoltage = false;
			for (size_t i = 0; i < 10; ++i)
			{
				if (battery.voltages[i] != UINT16_MAX)
				{
					voltage += battery.voltages[i];
					hasVoltage = true;
				}
			}
			for (size_t i = 0; i < 4; ++i)
			{
				if (battery.voltages_ext[i] != 0 && battery.voltages_ext[i] != UINT16_MAX)
				{
					voltage += battery.voltages_ext[i];
					hasVoltage = true;
				}
			}
			message["source"] = "BATTERY_STATUS";
			message["id"] = battery.id;
			message["voltageV"] = hasVoltage ? json(voltage * 0.001) : json(nullptr);
			message["currentA"] = battery.current_battery != -1
			                          ? json(battery.current_battery * 0.01)
			                          : json(nullptr);
			message["remainingPct"] = percent(battery.battery_remaining);
			message["temperatureC"] =
			    battery.temperature != INT16_MAX ? json(battery.temperature * 0.01) : json(nullptr);
			message["consumedMah"] = battery.current_consumed >= 0
			                             ? json(static_cast<int32_t>(battery.current_consumed))
			                             : json(nullptr);
			result["battery"] = std::move(message);
		}

		mavlink_gps_raw_int_t gps{};
		if (stream.snapshot<MavGpsRawINT>(gps, timestamp))
		{
			json message = age(timestamp, nowNs, staleAfterMs);
			message["valid"] = gps.fix_type >= 3 && coordinates(gps.lat, gps.lon);
			message["fixType"] = gps.fix_type;
			message["satellitesVisible"] =
			    gps.satellites_visible != UINT8_MAX ? json(gps.satellites_visible) : json(nullptr);
			message["hdop"] = gps.eph != UINT16_MAX ? json(gps.eph * 0.01) : json(nullptr);
			message["vdop"] = gps.epv != UINT16_MAX ? json(gps.epv * 0.01) : json(nullptr);
			message["latitudeDeg"] = gps.lat * 1e-7;
			message["longitudeDeg"] = gps.lon * 1e-7;
			message["altitudeMslM"] = gps.alt * 0.001;
			// Zero also denotes an absent MAVLink 2 extension; do not imply known ellipsoid height.
			message["altitudeEllipsoidM"] =
			    gps.alt_ellipsoid != 0 ? json(gps.alt_ellipsoid * 0.001) : json(nullptr);
			result["gps"] = std::move(message);
		}

		mavlink_home_position_t home{};
		if (stream.snapshot<MavHomePosition>(home, timestamp))
		{
			json message = age(timestamp, nowNs, staleAfterMs);
			message["valid"] = coordinates(home.latitude, home.longitude);
			message["latitudeDeg"] = home.latitude * 1e-7;
			message["longitudeDeg"] = home.longitude * 1e-7;
			message["altitudeMslM"] = home.altitude * 0.001;
			result["home"] = std::move(message);
		}

		mavlink_statustext_t status{};
		if (stream.snapshot<MavStatusText>(status, timestamp))
		{
			json message = age(timestamp, nowNs, staleAfterMs);
			message["severity"] = status.severity;
			message["text"] = std::string(status.text, strnlen(status.text, sizeof(status.text)));
			message["id"] = static_cast<uint16_t>(status.id);
			message["chunkSeq"] = status.chunk_seq;
			result["statusText"] = std::move(message);
		}
		return result;
	}
}
