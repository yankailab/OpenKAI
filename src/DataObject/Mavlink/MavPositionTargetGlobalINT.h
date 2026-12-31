// MavPositionTargetGlobalINT.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_MAVLINK_MAV_POSITION_TARGET_GLOBAL_INT_H
#define OPENKAI_DATA_OBJECT_MAVLINK_MAV_POSITION_TARGET_GLOBAL_INT_H

#include "MavMsgBase.h"

#include <cstdint>

namespace kai
{
	class MavPositionTargetGlobalINT : public MavMsgBase
	{
	public:
		MavPositionTargetGlobalINT();

		// for send message to IO
		const MAV_MSG_TSTAMP &add(mavlink_position_target_global_int_t &msg, uint8_t mySysID,
		                          uint8_t myComID);

		// for decode message received from IO
		void decode(const mavlink_message_t &msg) override;

		const mavlink_position_target_global_int_t &get() const
		{
			return m_msg;
		}

	protected:
		mavlink_position_target_global_int_t m_msg{};
	};

}
#endif
