// MavMsgBase.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_MAVLINK_MAV_MSG_BASE_H
#define OPENKAI_DATA_OBJECT_MAVLINK_MAV_MSG_BASE_H

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Waddress-of-packed-member"
#endif
#include <ardupilotmega/mavlink.h>
#include <mavlink_conversions.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include "../d_DataObjBase.h"

#include <mutex>
#include <shared_mutex>
#include <cstdint>
#include <climits>
#include <vector>

namespace kai
{
	typedef void (*CbMavMsg)(void *pMsg, void *pInst);

	struct MavCallback
	{
		void callback(void *pMavMsg);

		CbMavMsg m_pCbRecv = nullptr;
		void *m_pCbInst = nullptr;
	};

	struct MAV_MSG_TSTAMP
	{
		mavlink_message_t m_msgT{};
		uint64_t m_tStamp = 0;
	};

	class MavMsgBase
	{
	public:
		MavMsgBase();

		virtual ~MavMsgBase(void);

		uint32_t getID(void);

		// Decode the received MAVLink message without taking ownership.
		virtual void decode(const mavlink_message_t &msg);

		// The desired interval and allowed delay are in nanoseconds.
		bool bValid(void);
		void setDesiredInterval(int64_t tIntervalNsec);
		int64_t getDesiredInterval(void);
		bool bOnTime(void);

		// A zero timestamp samples getTns(). Otherwise use the supplied nanoseconds.
		void updateTstamp(uint64_t tStamp = 0);
		uint64_t getTstamp(void);

		// Callbacks borrow this object and the registered instance. Keep both alive through
		// dispatch. Removal from another thread waits for the current snapshot to finish.
		void callbackAll(void);
		bool addCbRecv(CbMavMsg pCb, void *pInst);
		void clearCbRecv(CbMavMsg pCb, void *pInst);
		void clearAllCbRecv(void);

	protected:
		// general
		uint32_t m_id = 0x7fffffff;
		uint64_t m_tStamp = 0;

		// A negative desired interval leaves the update rate unspecified.
		int64_t m_tDesiredInterval = -1;
		int64_t m_tActualInterval = LONG_MAX;
		int64_t m_tIntervalDelayAllowed = kNsPerSec / 10;

		// callback
		vector<MavCallback> m_vCbRecv;
		std::recursive_mutex m_cbMutex;

		// Encoding scratch buffer; d_MavlinkStream serializes access
		// and timestamps its queued copy.
		MAV_MSG_TSTAMP m_msgT{};
	};

}
#endif
