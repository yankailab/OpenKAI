// MavParamSet.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_MAVLINK_MAV_PARAM_SET_H
#define OPENKAI_DATA_OBJECT_MAVLINK_MAV_PARAM_SET_H

#include "MavMsgBase.h"

#include <cstdint>

namespace kai
{
	class MavParamSet : public MavMsgBase
	{
	public:
		MavParamSet();

		// for send message to IO
		const MAV_MSG_TSTAMP &add(mavlink_param_set_t &msg, uint8_t mySysID, uint8_t myComID);

		// for decode message received from IO
		void decode(const mavlink_message_t &msg) override;

		const mavlink_param_set_t &get() const
		{
			return m_msg;
		}

	protected:
		mavlink_param_set_t m_msg{};
	};

}
#endif
