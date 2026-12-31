// MavMountControl.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_MAVLINK_MAV_MOUNT_CONTROL_H
#define OPENKAI_DATA_OBJECT_MAVLINK_MAV_MOUNT_CONTROL_H

#include "MavMsgBase.h"

#include <cstdint>

namespace kai
{
	class MavMountControl : public MavMsgBase
	{
	public:
		MavMountControl();

		// for send message to IO
		const MAV_MSG_TSTAMP &add(mavlink_mount_control_t &msg, uint8_t mySysID, uint8_t myComID);

		// for decode message received from IO
		void decode(const mavlink_message_t &msg) override;

		const mavlink_mount_control_t &get() const
		{
			return m_msg;
		}

	protected:
		mavlink_mount_control_t m_msg{};
	};

}
#endif
