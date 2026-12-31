// MavSetPositionTargetLocalNED.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_MAVLINK_MAV_SET_POSITION_TARGET_LOCAL_NED_H
#define OPENKAI_DATA_OBJECT_MAVLINK_MAV_SET_POSITION_TARGET_LOCAL_NED_H

#include "MavMsgBase.h"

#include <cstdint>

namespace kai
{
	class MavSetPositionTargetLocalNED : public MavMsgBase
	{
	public:
		MavSetPositionTargetLocalNED();

		// for send message to IO
		const MAV_MSG_TSTAMP &add(mavlink_set_position_target_local_ned_t &msg, uint8_t mySysID,
		                          uint8_t myComID);

		// for decode message received from IO
		void decode(const mavlink_message_t &msg) override;

		const mavlink_set_position_target_local_ned_t &get() const
		{
			return m_msg;
		}

	protected:
		mavlink_set_position_target_local_ned_t m_msg{};
	};

}
#endif
