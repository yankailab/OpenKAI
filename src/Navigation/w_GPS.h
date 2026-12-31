// w_GPS.h
// Created on: Feb 23, 2019
// Author: yankai

#ifndef OPENKAI_NAVIGATION_W_GPS_H
#define OPENKAI_NAVIGATION_W_GPS_H

#include "../Base/w_ModuleBase.h"
#include "../DataObject/d_BytePacketStream.h"
#include "../Dependencies/minmea.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kai
{

	class w_GPS : public w_ModuleBase
	{
	public:
		w_GPS(void);
		virtual ~w_GPS() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual void console(void *pConsole) override;

	private:
		bool readByte(uint8_t *pB);
		bool readNMEA(void);
		void decodeNMEA(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_GPS *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_BytePacketStream *m_pBpStreamin = nullptr;
		uint64_t m_tLastBpStreamIn = 0;
		vector<uint8_t> m_vBytesIn;
		size_t m_iByteIn = 0;
		string m_msg = "";

		minmea_sentence_rmc m_rmc;
		minmea_sentence_gga m_gga;
		minmea_sentence_gst m_gst;
		minmea_sentence_gsv m_gsv;
		minmea_sentence_vtg m_vtg;
		minmea_sentence_zda m_zda;
	};

}
#endif
