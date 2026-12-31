// MavGlobalVisionPositionEstimate.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_MAVLINK_MAV_GLOBAL_VISION_POSITION_ESTIMATE_H
#define OPENKAI_DATA_OBJECT_MAVLINK_MAV_GLOBAL_VISION_POSITION_ESTIMATE_H

#include "MavMsgBase.h"

#include <cstdint>

namespace kai
{
	class MavGlobalVisionPositionEstimate : public MavMsgBase
	{
	public:
		MavGlobalVisionPositionEstimate();

		// for send message to IO
		const MAV_MSG_TSTAMP &add(mavlink_global_vision_position_estimate_t &msg, uint8_t mySysID,
		                          uint8_t myComID);

		// for decode message received from IO
		void decode(const mavlink_message_t &msg) override;

		const mavlink_global_vision_position_estimate_t &get() const
		{
			return m_msg;
		}

	protected:
		mavlink_global_vision_position_estimate_t m_msg{};
	};

}
#endif
