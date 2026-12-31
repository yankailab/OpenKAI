/*
 * _GPS.h
 *
 *  Created on: Feb 23, 2019
 *      Author: yankai
 */

#ifndef OpenKAI_src_Navigation__GPS_H_
#define OpenKAI_src_Navigation__GPS_H_

#include "../Base/w_ModuleBase.h"
#include "../DataObject/d_BytePacketStream.h"
#include "../Dependencies/minmea.h"

namespace kai
{

	class _GPS : public w_ModuleBase
	{
	public:
		_GPS(void);
		virtual ~_GPS();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual void console(void *pConsole);

	private:
		bool readByte(uint8_t *pB);
		bool readNMEA(void);
		void decodeNMEA(void);
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((_GPS *)This)->update();
			return NULL;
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
