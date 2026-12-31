// MavButtonChange.h
// Created on: Oct 27, 2026

#ifndef OPENKAI_DATA_OBJECT_MAVLINK_MAV_BUTTON_CHANGE_H
#define OPENKAI_DATA_OBJECT_MAVLINK_MAV_BUTTON_CHANGE_H

#include "MavMsgBase.h"

#include <cstdint>

namespace kai
{
	class MavButtonChange : public MavMsgBase
	{
	public:
		MavButtonChange();

		// for send message to IO
		const MAV_MSG_TSTAMP &add(mavlink_button_change_t &msg, uint8_t mySysID, uint8_t myComID);

		// for decode message received from IO
		void decode(const mavlink_message_t &msg) override;

		const mavlink_button_change_t &get() const
		{
			return m_msg;
		}

	protected:
		mavlink_button_change_t m_msg{};
	};

}
#endif
