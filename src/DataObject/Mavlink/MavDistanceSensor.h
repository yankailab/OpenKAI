// MavDistanceSensor.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_MAVLINK_MAV_DISTANCE_SENSOR_H
#define OPENKAI_DATA_OBJECT_MAVLINK_MAV_DISTANCE_SENSOR_H

#include "MavMsgBase.h"

#include <cstdint>

namespace kai
{
	class MavDistanceSensor : public MavMsgBase
	{
	public:
		MavDistanceSensor();

		// for send message to IO
		const MAV_MSG_TSTAMP &add(mavlink_distance_sensor_t &msg, uint8_t mySysID, uint8_t myComID);

		// for decode message received from IO
		void decode(const mavlink_message_t &msg) override;

		const mavlink_distance_sensor_t &get() const
		{
			return m_msg;
		}

	protected:
		mavlink_distance_sensor_t m_msg{};
	};

}
#endif
