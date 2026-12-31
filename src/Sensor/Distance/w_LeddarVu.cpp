// Created on: Nov 4, 2016
// Author: yankai
#include "w_LeddarVu.h"
#include "DistancePoint.h"
#include "../../UI/w_Console.h"

namespace kai
{

	w_LeddarVu::w_LeddarVu()
	{
	}

	w_LeddarVu::~w_LeddarVu()
	{
		if (m_pT)
		{
			m_pT->join();
		}
		if (m_pMb)
		{
			modbus_close(m_pMb);
			modbus_free(m_pMb);
		}
	}

	bool w_LeddarVu::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "nDiv", m_nDiv);
		IF_F(m_nDiv <= 0 || m_nDiv > kLEDDARMaxDetections);
		jKv(config, "fovH", m_fovH);
		IF_F(!std::isfinite(m_fovH) || m_fovH <= 0 || m_fovH > 360);
		jKv<float>(config, "vRange", m_vRange);
		IF_F(!m_vRange.allFinite() || m_vRange.x() < 0 || m_vRange.x() >= m_vRange.y());

		jKv(config, "port", m_port);
		jKv(config, "baud", m_baud);
		jKv(config, "slaveAddr", m_slaveAddr);
		jKv(config, "bUse0x41", m_bUse0x41);

		jKv(config, "nAccumulationsExpo", m_nAccumulationsExpo);
		jKv(config, "nOversamplingsExpo", m_nOversamplingsExpo);
		jKv(config, "nPoint", m_nPoint);
		jKv(config, "lightSrcPwr", m_lightSrcPwr);
		jKv(config, "bAutoLightSrcPwr", m_bAutoLightSrcPwr);
		jKv(config, "bDemergeObj", m_bDemergeObj);
		jKv(config, "bStaticNoiseRemoval", m_bStaticNoiseRemoval);
		jKv(config, "bPrecicion", m_bPrecision);
		jKv(config, "bSaturationCompensation", m_bSaturationCompensation);
		jKv(config, "bOvershootManagement", m_bOvershootManagement);
		jKv(config, "oprMode", m_oprMode);

		return true;
	}

	bool w_LeddarVu::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["nDiv"] = m_nDiv;
		config["fovH"] = m_fovH;
		config["vRange"] = {m_vRange.x(), m_vRange.y()};
		config["port"] = m_port;
		config["baud"] = m_baud;
		config["slaveAddr"] = m_slaveAddr;
		config["bUse0x41"] = m_bUse0x41;
		config["nAccumulationsExpo"] = m_nAccumulationsExpo;
		config["nOversamplingsExpo"] = m_nOversamplingsExpo;
		config["nPoint"] = m_nPoint;
		config["lightSrcPwr"] = m_lightSrcPwr;
		config["bAutoLightSrcPwr"] = m_bAutoLightSrcPwr;
		config["bDemergeObj"] = m_bDemergeObj;
		config["bStaticNoiseRemoval"] = m_bStaticNoiseRemoval;
		config["bPrecicion"] = m_bPrecision;
		config["bSaturationCompensation"] = m_bSaturationCompensation;
		config["bOvershootManagement"] = m_bOvershootManagement;
		config["oprMode"] = m_oprMode;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_LeddarVu::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName;
		jKv(config, "d_PCLFrameOut", instanceName);
		m_pPCLout = dynamic_cast<d_PCLFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pPCLout, "d_PCLFrameOut not found: " + instanceName);

		return true;
	}

	bool w_LeddarVu::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_LeddarVu::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);

		string msg;
		msg += "nDiv=" + i2str(m_nDiv);
		msg += ", nDet=" + i2str(m_nDetection);
		msg += ", lightSrcPwr=" + i2str(m_lightSrcPwr);
		msg += ", tStamp=" + i2str(static_cast<int>(m_pT->getTfromNs()));
		pC->addMsg(msg);

		NULL_(m_pPCLout);
		vector<GEOMETRY_POINT> points;
		m_pPCLout->get(points);
		msg = "";
		for (const GEOMETRY_POINT &point : points)
		{
			const float distanceM = point.m_tStamp ? point.m_vP.norm() : -1;
			msg += " | " + f2str(distanceM) + " (" + f2str(point.m_vC.x()) + ")";
		}
		pC->addMsg(msg + " |");
	}

	bool w_LeddarVu::open(void)
	{
		m_pMb = modbus_new_rtu(m_port.c_str(), m_baud, 'N', 8, 1);
		if (m_pMb == nullptr)
		{
			m_pMb = nullptr;
			LOG_E("Cannot create the libmodbus context");
			return false;
		}

		modbus_set_debug(m_pMb, false);

		if (modbus_connect(m_pMb) != 0)
		{
			LOG_E("Modbus connection failed");
			modbus_free(m_pMb);
			m_pMb = nullptr;
			return false;
		}

		if (modbus_set_slave(m_pMb, m_slaveAddr) != 0)
		{
			LOG_E("Error setting slave id");
			m_slaveAddr = -1;
			return false;
		}

		// We send a MODBUS_SERVER_ID request to determine if we are talking to a Leddar sensor.
		uint8_t buf[256];
		buf[0] = 1;
		buf[1] = 0x11; // Request MODBUS_SERVER_ID

		if (modbus_send_raw_request(m_pMb, buf, 2) < 2)
		{
			LOG_E("Error sending MODBUS_SERVER_ID request");
			return false;
		}

		memset(buf, 0, sizeof buf);
		const int nReceived = modbus_receive_confirmation(m_pMb, buf);
		if (nReceived < 0)
		{
			LOG_E("Error receiving data from the sensor: " + i2str(errno));
			return false;
		}

		LOG_I("Received " + i2str(nReceived) + " bytes from the sensor");

		if (nReceived < 155)
		{
			LOG_E("Unexpected answer");
			return false;
		}

		if (!((buf[0] == 1) && (buf[1] == 0x11)))
		{
			LOG_E("Bad address or function");
			return false;
		}

		if ((buf[2 + 150] == 9) && (buf[2 + 151] == 0))
		{
			LOG_I("LeddarTech M16");
		}
		else if ((buf[2 + 150] == 7) && (buf[2 + 151] == 0))
		{
			LOG_I("LeddarTech evaluation kit");
		}
		else if ((buf[2 + 50] == 10) && (buf[2 + 51] == 0))
		{
			LOG_I("LeddarOne (please use the LeddarOne sample)");
		}
		else
		{
			string str = "";
			for (int i = 0; i < nReceived; i++)
			{
				str += (buf[i] >= 32) ? buf[i] : ' ';
			}

			string::size_type iSensor = str.find("Sensor");
			if (iSensor != string::npos)
			{
				str = str.substr(iSensor, 20);
			}

			LOG_I(str);
		}

		modbus_write_register(m_pMb, 0, m_nAccumulationsExpo);
		modbus_write_register(m_pMb, 1, m_nOversamplingsExpo);
		modbus_write_register(m_pMb, 2, m_nPoint);
		modbus_write_register(m_pMb, 5, m_lightSrcPwr);
		modbus_write_register(m_pMb, 10, m_oprMode);

		uint16_t acOpt = 0;
		if (m_bAutoLightSrcPwr)
		{
			acOpt |= 1;
		}
		if (m_bDemergeObj)
		{
			acOpt |= 1 << 1;
		}
		if (m_bStaticNoiseRemoval)
		{
			acOpt |= 1 << 2;
		}
		if (m_bPrecision)
		{
			acOpt |= 1 << 3;
		}
		if (m_bSaturationCompensation)
		{
			acOpt |= 1 << 4;
		}
		if (m_bOvershootManagement)
		{
			acOpt |= 1 << 5;
		}
		modbus_write_register(m_pMb, 6, acOpt);

		return true;
	}

	bool w_LeddarVu::updateLidar(void)
	{
		IF_F(!m_pMb || !m_pPCLout);

		const int nRegisters = 15 + m_nDiv * 2;
		vector<uint16_t> reg(nRegisters);
		const int nRead = modbus_read_input_registers(m_pMb, 1, nRegisters, reg.data());
		IF_F(nRead != nRegisters || reg[0] == 0);
		// The response layout must match the configured division count.
		IF_F(reg[1] != m_nDiv);

		m_nDetection = reg[10];
		m_lightSrcPwr = reg[11];
		const uint64_t tStamp = getTns();
		vector<GEOMETRY_POINT> points(m_nDiv);
		for (int i = 0; i < m_nDiv; i++)
		{
			const float distanceM = reg[15 + i] * 0.01f;
			const float amplitude = reg[15 + m_nDiv + i] / 64.0f;
			points[i] = distancePoint(distanceM, amplitude, i, m_nDiv, m_fovH, m_vRange, tStamp);
		}
		m_pPCLout->set(points, tStamp);
		return true;
	}

	bool w_LeddarVu::updateLidarFast(void)
	{
		IF_F(!m_pMb || !m_pPCLout);

		// This version of the ReadDetections function uses the 0x41 function code.
		// It reduces the overhead and is the recommended way of reading measurements.

		// Read 5 holding registers from address 1
		uint8_t rawReq[] =
			{static_cast<uint8_t>(m_slaveAddr), 0x41};
		uint8_t rsp[MODBUS_TCP_MAX_ADU_LENGTH];

		// if (modbus_send_raw_request(m_pMb, rawReq, ARRAYSIZE(rawReq)) < 0)
		if (modbus_send_raw_request(m_pMb, rawReq, 2) < 0)
		{
			LOG_E("Error sending command 0x41, errno = " + i2str(errno));
			return false;
		}

		// We had to add support for 0x41 in 'compute_data_length_after_meta()' in "modbus.c".
		const int iResponseLength = modbus_receive_confirmation(m_pMb, rsp);
		if (iResponseLength < 3)
		{
			LOG_E("Error receiving response for command 0x41, length = " + i2str(iResponseLength) +
			      "; errno = " + i2str(errno));
			return false;
		}

		const int nDetection = rsp[2];
		IF_F(nDetection > kLEDDARMaxDetections || iResponseLength < 3 + nDetection * 5);

		const uint64_t tStamp = getTns();
		vector<GEOMETRY_POINT> points(m_nDiv);
		for (int detectionIdx = 0; detectionIdx < nDetection; detectionIdx++)
		{
			const uint8_t *pDetection = rsp + 3 + 5 * detectionIdx;
			int iDiv = pDetection[4] >> 4;
			IF_CONT(iDiv >= m_nDiv);

			const float distanceM = (pDetection[0] | (pDetection[1] << 8)) * 0.01f;
			const float amplitude = (pDetection[2] | (pDetection[3] << 8)) / 64.0f;
			GEOMETRY_POINT point =
			    distancePoint(distanceM, amplitude, iDiv, m_nDiv, m_fovH, m_vRange, tStamp);
			// Retain the nearest valid return when a channel has multiple detections.
			if (!points[iDiv].m_tStamp || (point.m_tStamp &&
				point.m_vP.squaredNorm() < points[iDiv].m_vP.squaredNorm()))
			{
				points[iDiv] = point;
			}
		}
		m_nDetection = nDetection;
		m_pPCLout->set(points, tStamp);
		return true;
	}

	void w_LeddarVu::update(void)
	{
		while (m_pT->bRun())
		{
			if (!m_pMb)
			{
				if (!open())
				{
					m_pT->sleepT(kNsPerSec);
					continue;
				}
			}

			m_pT->autoFPS();

			if (m_bUse0x41)
			{
				updateLidarFast();
			}
			else
			{
				updateLidar();
			}
		}
	}

}
