#ifndef OPENKAI_ACTUATOR_MOTOR_W_DDSM_H
#define OPENKAI_ACTUATOR_MOTOR_W_DDSM_H

#include "../w_ActuatorBase.h"
#include "../../DataObject/d_BytePacketStream.h"
#include "../../Utility/util.h"

#include <cstdint>
#include <string>
#include <vector>

constexpr int kDDSMCommandBytes = 10;

namespace kai
{
	class w_SerialPort;

	enum DDSM_MODE
	{
		ddsm_current = 0x01,
		ddsm_speed = 0x02,
		ddsm_pos = 0x03,
	};

	class w_DDSM : public w_ActuatorBase
	{
	public:
		w_DDSM();
		~w_DDSM() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		bool start(void) override;
		void stop(void) override;
		virtual bool check(void) override;
		void console(void *pConsole) override;
		void jsonCmd(const json &request, void *pJSONBase) override;

	protected:
		string motorCommand(const string &cmd, const json &request);
		string addressCommand(const string &cmd, const json &request);
		string startMove(const json &request, bool allowNoFeedback);
		bool connected(void);
		bool outputReady(bool allowNoFeedback);
		uint64_t serialGeneration(void);
		void sendMode(void);
		void sendFrame(vector<uint8_t> data);
		void setOutput(int16_t value, bool brake = false);
		void stopOutput(bool brake = false);
		void readCMD(void);
		void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_DDSM *>(pInstance))->update();
			return nullptr;
		}

		void updateR(void);

		static void *getUpdateR(void *pInstance)
		{
			(static_cast<w_DDSM *>(pInstance))->updateR();
			return nullptr;
		}

	protected:
		w_Thread *m_pTr = nullptr;
		d_BytePacketStream *m_pBpStreamout = nullptr;
		d_BytePacketStream *m_pBpStreamin = nullptr;
		vector<uint8_t> m_rx;
		uint64_t m_tLastPacket = 0;
		uint64_t m_tFeedback = 0;
		uint64_t m_tFindID = 0;
		int m_feedbackMode = 0;
		int m_errorCode = 0;
		int m_temperature = -1;
		uint64_t m_tRequest = 0;
		bool m_findID = false;
		bool m_query = false;
		bool m_driving = false;
		bool m_allowNoFeedback = false;
		bool m_standalone = false;
		w_SerialPort *m_pSerial = nullptr;
		uint64_t m_txGeneration = 0;
		uint64_t m_txCount = 0;
		uint64_t m_rxCount = 0;
		uint64_t m_rxBytes = 0;
	};

}
#endif
