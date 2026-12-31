// MavMissionItemInt.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_MAVLINK_MAV_MISSION_ITEM_INT_H
#define OPENKAI_DATA_OBJECT_MAVLINK_MAV_MISSION_ITEM_INT_H

#include "MavMsgBase.h"

#include <cstdint>

namespace kai
{
	class MavMissionItemInt : public MavMsgBase
	{
	public:
		MavMissionItemInt();

		// for send message to IO
		const MAV_MSG_TSTAMP &add(mavlink_mission_item_int_t &msg, uint8_t mySysID,
		                          uint8_t myComID);

		// for decode message received from IO
		void decode(const mavlink_message_t &msg) override;

		const mavlink_mission_item_int_t &get() const
		{
			return m_msg;
		}

	protected:
		mavlink_mission_item_int_t m_msg{};
	};

}
#endif
