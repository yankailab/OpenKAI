// w_GPS.cpp
// Created on: Feb 23, 2019
// Author: yankai

#include "w_GPS.h"
#include "../UI/w_Console.h"

namespace kai
{

	w_GPS::w_GPS()
	{
	}

	w_GPS::~w_GPS()
	{
	}

	bool w_GPS::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());

		return true;
	}

	bool w_GPS::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_GPS::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "d_BytePacketStreamIn", instanceName);
		m_pBpStreamin =
		    dynamic_cast<d_BytePacketStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pBpStreamin, "d_BytePacketStreamIn not found: " + instanceName);

		return true;
	}

	bool w_GPS::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_GPS::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		if (!m_pBpStreamin)
		{
			pC->addMsg("Input stream unavailable");
			return;
		}

		// RMC
		pC->addMsg("RMC");
		pC->addMsg("Raw: lat=" + i2str(m_rmc.latitude.value) + "/" + i2str(m_rmc.latitude.scale) +
		           ", lon=" + i2str(m_rmc.longitude.value) + "/" + i2str(m_rmc.longitude.scale) +
		           ", spd=" + i2str(m_rmc.speed.value) + "/" + i2str(m_rmc.speed.scale));

		pC->addMsg("Fixed-point: lat=" + i2str(minmea_rescale(&m_rmc.latitude, 1000)) +
		           ", lon=" + i2str(minmea_rescale(&m_rmc.longitude, 1000)) +
		           ", spd=" + i2str(minmea_rescale(&m_rmc.speed, 1000)));

		pC->addMsg("Floating-point: lat=" + f2str(minmea_tocoord(&m_rmc.latitude)) +
		           ", lon=" + f2str(minmea_tocoord(&m_rmc.longitude)) +
		           ", spd=" + f2str(minmea_tofloat(&m_rmc.speed)));

		// GGA
		pC->addMsg("GGA");
		pC->addMsg("Fix quality: " + i2str(m_gga.fix_quality));

		// GST
		pC->addMsg("GST");
		pC->addMsg("Raw latErr=" + i2str(m_gst.latitude_error_deviation.value) + "/" +
		           i2str(m_gst.latitude_error_deviation.scale) +
		           ", lonErr=" + i2str(m_gst.longitude_error_deviation.value) + "/" +
		           i2str(m_gst.longitude_error_deviation.scale) +
		           ", altErr=" + i2str(m_gst.altitude_error_deviation.value) + "/" +
		           i2str(m_gst.altitude_error_deviation.scale));

		pC->addMsg(
		    "Fixed-point: latErr=" + i2str(minmea_rescale(&m_gst.latitude_error_deviation, 10)) +
		    ", lonErr=" + i2str(minmea_rescale(&m_gst.longitude_error_deviation, 10)) +
		    ", altErr=" + i2str(minmea_rescale(&m_gst.altitude_error_deviation, 10)));

		pC->addMsg(
		    "Floating-point: latErr=" + f2str(minmea_tofloat(&m_gst.latitude_error_deviation)) +
		    ", lonErr=" + f2str(minmea_tofloat(&m_gst.longitude_error_deviation)) +
		    ", altErr=" + f2str(minmea_tofloat(&m_gst.altitude_error_deviation)));

		// GSV
		pC->addMsg("GSV");
		pC->addMsg("nMessage: " + i2str(m_gsv.msg_nr) + "/" + i2str(m_gsv.total_msgs));
		pC->addMsg("nSattelites: " + i2str(m_gsv.total_sats));

		// VTG
		pC->addMsg("VTG");
		pC->addMsg("True track degrees: " + f2str(minmea_tofloat(&m_vtg.true_track_degrees)));
		pC->addMsg("Magnetic track degrees: " +
		           f2str(minmea_tofloat(&m_vtg.magnetic_track_degrees)));
		pC->addMsg("Speed knots: " + f2str(minmea_tofloat(&m_vtg.speed_knots)));
		pC->addMsg("speed kph: " + f2str(minmea_tofloat(&m_vtg.speed_kph)));

		// ZDA
		pC->addMsg("ZDA");
		pC->addMsg("" + i2str(m_zda.time.hours) + ":" + i2str(m_zda.time.minutes) + ":" +
		           i2str(m_zda.time.seconds) + " " + i2str(m_zda.date.day) + "." +
		           i2str(m_zda.date.month) + "." + i2str(m_zda.date.year) + " UTC%+" +
		           i2str(m_zda.hour_offset) + ":" + i2str(m_zda.minute_offset));
	}

	bool w_GPS::readByte(uint8_t *pB)
	{
		NULL_F(m_pBpStreamin);
		if (m_iByteIn == m_vBytesIn.size())
		{
			vector<BYTE_PACKET> vPacket;
			m_pBpStreamin->get(vPacket, m_tLastBpStreamIn);
			m_vBytesIn.clear();
			m_iByteIn = 0;
			for (const BYTE_PACKET &packet : vPacket)
			{
				m_vBytesIn.insert(m_vBytesIn.end(), packet.m_vB.begin(), packet.m_vB.end());
				m_tLastBpStreamIn = packet.m_tStamp;
			}
		}

		IF_F(m_iByteIn == m_vBytesIn.size());
		*pB = m_vBytesIn[m_iByteIn++];
		return true;
	}

	bool w_GPS::readNMEA(void)
	{
		uint8_t byte;
		while (readByte(&byte))
		{
			const char ch = static_cast<char>(byte);

			if (m_msg.length() == 0)
			{
				if (ch == '$' || ch == '!')
				{
					m_msg += ch;
				}
				continue;
			}

			constexpr char kCRLF[] = "\x0d\x0a";
			OPENKAI_RETURN_IF(ch == kCRLF[0], true);

			m_msg += ch;
		}

		return false;
	}

	void w_GPS::decodeNMEA(void)
	{
		switch (minmea_sentence_id(m_msg.c_str(), false))
		{
		case MINMEA_SENTENCE_RMC:
		{
			if (minmea_parse_rmc(&m_rmc, m_msg.c_str()))
			{
				LOG_I("$xxRMC: raw coordinates and speed: lat=" + i2str(m_rmc.latitude.value) +
				      "/" + i2str(m_rmc.latitude.scale) + ", lon=" + i2str(m_rmc.longitude.value) +
				      "/" + i2str(m_rmc.longitude.scale) + ", spd=" + i2str(m_rmc.speed.value) +
				      "/" + i2str(m_rmc.speed.scale));

				LOG_I(
				    "$xxRMC fixed-point coordinates and speed scaled to three decimal places: lat=" +
				    i2str(minmea_rescale(&m_rmc.latitude, 1000)) +
				    ", lon=" + i2str(minmea_rescale(&m_rmc.longitude, 1000)) +
				    ", spd=" + i2str(minmea_rescale(&m_rmc.speed, 1000)));

				LOG_I("$xxRMC floating point degree coordinates and speed: lat=" +
				      f2str(minmea_tocoord(&m_rmc.latitude)) +
				      ", lon=" + f2str(minmea_tocoord(&m_rmc.longitude)) +
				      ", spd=" + f2str(minmea_tofloat(&m_rmc.speed)));
			}
			else
			{
				LOG_E("Sentence not parsed: " + m_msg);
			}
		}
		break;

		case MINMEA_SENTENCE_GGA:
		{
			if (minmea_parse_gga(&m_gga, m_msg.c_str()))
			{
				LOG_I("$xxGGA: fix quality: " + i2str(m_gga.fix_quality));
			}
			else
			{
				LOG_E("Sentence not parsed: " + m_msg);
			}
		}
		break;

		case MINMEA_SENTENCE_GST:
		{
			if (minmea_parse_gst(&m_gst, m_msg.c_str()))
			{
				LOG_I("$xxGST: raw latitude,longitude and altitude error deviation: " +
				      i2str(m_gst.latitude_error_deviation.value) +
				      i2str(m_gst.latitude_error_deviation.scale) +
				      i2str(m_gst.longitude_error_deviation.value) +
				      i2str(m_gst.longitude_error_deviation.scale) +
				      i2str(m_gst.altitude_error_deviation.value) +
				      i2str(m_gst.altitude_error_deviation.scale));

				LOG_I(
				    "$xxGST fixed point latitude,longitude and altitude error deviation scaled to one decimal place: " +
				    i2str(minmea_rescale(&m_gst.latitude_error_deviation, 10)) +
				    i2str(minmea_rescale(&m_gst.longitude_error_deviation, 10)) +
				    i2str(minmea_rescale(&m_gst.altitude_error_deviation, 10)));

				LOG_I(
				    "$xxGST floating point degree latitude, longitude and altitude error deviation: " +
				    f2str(minmea_tofloat(&m_gst.latitude_error_deviation)) +
				    f2str(minmea_tofloat(&m_gst.longitude_error_deviation)) +
				    f2str(minmea_tofloat(&m_gst.altitude_error_deviation)));
			}
			else
			{
				LOG_E("Sentence not parsed: " + m_msg);
			}
		}
		break;

		case MINMEA_SENTENCE_GSV:
		{
			if (minmea_parse_gsv(&m_gsv, m_msg.c_str()))
			{
				LOG_I("$xxGSV: message: " + i2str(m_gsv.msg_nr) + "/" + i2str(m_gsv.total_msgs));
				LOG_I("$xxGSV: sattelites in view: " + i2str(m_gsv.total_sats));

				for (int i = 0; i < 4; i++)
				{
					LOG_I("$xxGSV: sat nr " + i2str(m_gsv.sats[i].nr) +
					      ", elevation: " + i2str(m_gsv.sats[i].elevation) +
					      ", azimuth: " + i2str(m_gsv.sats[i].azimuth) +
					      ", snr: " + i2str(m_gsv.sats[i].snr) + "dbm");
				}
			}
			else
			{
				LOG_E("Sentence not parsed: " + m_msg);
			}
		}
		break;

		case MINMEA_SENTENCE_VTG:
		{
			if (minmea_parse_vtg(&m_vtg, m_msg.c_str()))
			{
				LOG_I("$xxVTG: true track degrees = " +
				      f2str(minmea_tofloat(&m_vtg.true_track_degrees)));
				LOG_I("magnetic track degrees = " +
				      f2str(minmea_tofloat(&m_vtg.magnetic_track_degrees)));
				LOG_I("speed knots = " + f2str(minmea_tofloat(&m_vtg.speed_knots)));
				LOG_I("speed kph = " + f2str(minmea_tofloat(&m_vtg.speed_kph)));
			}
			else
			{
				LOG_E("Sentence not parsed: " + m_msg);
			}
		}
		break;

		case MINMEA_SENTENCE_ZDA:
		{
			if (minmea_parse_zda(&m_zda, m_msg.c_str()))
			{
				LOG_I("$xxZDA: " + i2str(m_zda.time.hours) + ":" + i2str(m_zda.time.minutes) + ":" +
				      i2str(m_zda.time.seconds) + " " + i2str(m_zda.date.day) + "." +
				      i2str(m_zda.date.month) + "." + i2str(m_zda.date.year) + " UTC%+" +
				      i2str(m_zda.hour_offset) + ":" + i2str(m_zda.minute_offset));
			}
			else
			{
				LOG_E("Sentence not parsed: " + m_msg);
			}
		}
		break;

		case MINMEA_INVALID:
		{
			LOG_E("Invalid sentence: " + m_msg);
		}
		break;

		default:
		{
			LOG_E("Sentence not parsed: " + m_msg);
		}
		break;
		}
	}

	void w_GPS::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			if (readNMEA())
			{
				decodeNMEA();
				m_msg = "";
			}
		}
	}

}
