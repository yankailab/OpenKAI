// MavRcChannels.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_MAVLINK_MAV_RC_CHANNELS_H
#define OPENKAI_DATA_OBJECT_MAVLINK_MAV_RC_CHANNELS_H

#include "MavMsgBase.h"

#include <cstdint>

namespace kai
{
	class MavRcChannels : public MavMsgBase
	{
	public:
		MavRcChannels();

		// for send message to IO
		const MAV_MSG_TSTAMP &add(mavlink_rc_channels_t &msg, uint8_t mySysID, uint8_t myComID);

		// for decode message received from IO
		void decode(const mavlink_message_t &msg) override;

		uint16_t getRC(int iChan);

		const mavlink_rc_channels_t &get() const
		{
			return m_msg;
		}

		uint16_t *m_pChan[19] = {
		    nullptr, &m_msg.chan1_raw, &m_msg.chan2_raw, &m_msg.chan3_raw,
		    &m_msg.chan4_raw, &m_msg.chan5_raw, &m_msg.chan6_raw, &m_msg.chan7_raw,
		    &m_msg.chan8_raw, &m_msg.chan9_raw, &m_msg.chan10_raw, &m_msg.chan11_raw,
		    &m_msg.chan12_raw, &m_msg.chan13_raw, &m_msg.chan14_raw, &m_msg.chan15_raw,
		    &m_msg.chan16_raw, &m_msg.chan17_raw, &m_msg.chan18_raw};

	protected:
		mavlink_rc_channels_t m_msg{};
	};

}
#endif
