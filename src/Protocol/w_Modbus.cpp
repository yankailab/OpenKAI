#include "w_Modbus.h"

namespace kai
{

	w_Modbus::w_Modbus()
	{
	}

	w_Modbus::~w_Modbus()
	{
		stop();
		close();
	}

	bool w_Modbus::loadConfig(void)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		// A reload must not delete a running reconnect worker.
		if (m_pT)
		{
			IF_F(!Base::loadConfig());
		}
		else
		{
			IF_F(!w_ModuleBase::loadConfig());
		}
		closeLocked();
		const json &config = *m_pJ;

		jKv(config, "bModbusDebug", m_bModbusDebug);
		jKv(config, "nErrReconnect", m_nErrReconnect);
		jKv(config, "rtuPort", m_rtuPort);
		jKv(config, "rtuParity", m_rtuParity);
		jKv(config, "rtuBaud", m_rtuBaud);
		jKv(config, "rtuDataBits", m_rtuDataBits);
		jKv(config, "rtuStopBits", m_rtuStopBits);
		jKv(config, "tcpAddr", m_tcpAddr);
		jKv(config, "tcpPort", m_tcpPort);
		jKv(config, "tIntervalUsec", m_tIntervalUsec);
		jKv(config, "tOutSec", m_tOutSec);
		jKv(config, "tOutUSec", m_tOutUSec);
		jKv(config, "modbusType", m_type);

		if (!validConfigLocked())
		{
			m_bConnectRequested = false;
			return false;
		}
		return true;
	}

	bool w_Modbus::saveConfig(bool bExport)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["bModbusDebug"] = m_bModbusDebug;
		config["nErrReconnect"] = m_nErrReconnect;
		config["rtuPort"] = m_rtuPort;
		config["rtuParity"] = m_rtuParity;
		config["rtuBaud"] = m_rtuBaud;
		config["rtuDataBits"] = m_rtuDataBits;
		config["rtuStopBits"] = m_rtuStopBits;
		config["tcpAddr"] = m_tcpAddr;
		config["tcpPort"] = m_tcpPort;
		config["tIntervalUsec"] = m_tIntervalUsec;
		config["tOutSec"] = m_tOutSec;
		config["tOutUSec"] = m_tOutUSec;
		config["modbusType"] = m_type;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Modbus::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_Modbus::stop(void)
	{
		// Do not hold m_mutex while waiting for a worker that also needs it.
		if (m_pT)
		{
			m_pT->join();
		}
	}

	bool w_Modbus::check(void)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return checkLocked();
	}

	bool w_Modbus::open(void)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_bConnectRequested = true;
		return openLocked();
	}

	bool w_Modbus::bOpen(void)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_bOpened;
	}

	void w_Modbus::close(void)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_bConnectRequested = false;
		closeLocked();
	}

	void w_Modbus::setType(const string &value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_type = value;
	}

	string w_Modbus::getType(void) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_type;
	}

	void w_Modbus::setRtuPort(const string &value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_rtuPort = value;
	}

	string w_Modbus::getRtuPort(void) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_rtuPort;
	}

	void w_Modbus::setRtuParity(const string &value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_rtuParity = value;
	}

	string w_Modbus::getRtuParity(void) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_rtuParity;
	}

	void w_Modbus::setRtuBaud(int value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_rtuBaud = value;
	}

	int w_Modbus::getRtuBaud(void) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_rtuBaud;
	}

	void w_Modbus::setRtuDataBits(int value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_rtuDataBits = value;
	}

	int w_Modbus::getRtuDataBits(void) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_rtuDataBits;
	}

	void w_Modbus::setRtuStopBits(int value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_rtuStopBits = value;
	}

	int w_Modbus::getRtuStopBits(void) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_rtuStopBits;
	}

	void w_Modbus::setTcpAddr(const string &value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_tcpAddr = value;
	}

	string w_Modbus::getTcpAddr(void) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_tcpAddr;
	}

	void w_Modbus::setTcpPort(int value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_tcpPort = value;
	}

	int w_Modbus::getTcpPort(void) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_tcpPort;
	}

	void w_Modbus::setModbusDebug(bool value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_bModbusDebug = value;
	}

	bool w_Modbus::getModbusDebug(void) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_bModbusDebug;
	}

	void w_Modbus::setErrReconnect(int value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_nErrReconnect = value;
	}

	int w_Modbus::getErrReconnect(void) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_nErrReconnect;
	}

	void w_Modbus::setIntervalUsec(uint64_t value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_tIntervalUsec = value;
	}

	uint64_t w_Modbus::getIntervalUsec(void) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_tIntervalUsec;
	}

	void w_Modbus::setResponseTimeout(uint32_t sec, uint32_t usec)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_tOutSec = sec;
		m_tOutUSec = usec;
	}

	void w_Modbus::getResponseTimeout(uint32_t &sec, uint32_t &usec) const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		sec = m_tOutSec;
		usec = m_tOutUSec;
	}

	// Function code: 2
	int w_Modbus::readInputBits(int iSlave, int addr, int nB, uint8_t *pB)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		OPENKAI_RETURN_IF(!checkLocked(), -1);
		OPENKAI_RETURN_IF_NULL(pB, -1);

		int result = -1;

		if (modbus_set_slave(m_pMb, iSlave) == 0)
		{
			result = modbus_read_input_bits(m_pMb, addr, nB, pB);
			if (result == -1)
			{
				m_iErr++;
				LOG_I("Modbus_read_input_bits (2) failed: " + string(modbus_strerror(errno)));
			}
		}

		modbus_flush(m_pMb);

		return result;
	}

	// Function code: 3
	int w_Modbus::readRegisters(int iSlave, int addr, int nRegister, uint16_t *pB)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		OPENKAI_RETURN_IF(!checkLocked(), -1);
		OPENKAI_RETURN_IF_NULL(pB, -1);

		int result = -1;

		if (modbus_set_slave(m_pMb, iSlave) == 0)
		{
			result = modbus_read_registers(m_pMb, addr, nRegister, pB);
			if (result == -1)
			{
				m_iErr++;
				LOG_I("Modbus_read_registers (3) failed: " + string(modbus_strerror(errno)));
			}
		}

		modbus_flush(m_pMb);

		return result;
	}

	// Function code: 5
	int w_Modbus::writeBit(int iSlave, int addr, bool bStatus)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		OPENKAI_RETURN_IF(!checkLocked(), -1);

		int result = -1;

		if (modbus_set_slave(m_pMb, iSlave) == 0)
		{
			result = modbus_write_bit(m_pMb, addr, bStatus);
			if (result == -1)
			{
				m_iErr++;
				LOG_I("Modbus_write_bit (5) failed: " + string(modbus_strerror(errno)));
			}
		}

		modbus_flush(m_pMb);
		usleep(m_tIntervalUsec);

		return result;
	}

	// Function code: 6
	int w_Modbus::writeRegister(int iSlave, int addr, int value)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		OPENKAI_RETURN_IF(!checkLocked(), -1);

		int result = -1;

		if (modbus_set_slave(m_pMb, iSlave) == 0)
		{
			result = modbus_write_register(m_pMb, addr, value);
			if (result == -1)
			{
				m_iErr++;
				LOG_I("Modbus_write_register (6) failed: " + string(modbus_strerror(errno)));
			}
		}

		modbus_flush(m_pMb);
		usleep(m_tIntervalUsec);

		return result;
	}

	// Function code: 10
	int w_Modbus::writeRegisters(int iSlave, int addr, int nRegister, uint16_t *pB)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		OPENKAI_RETURN_IF(!checkLocked(), -1);
		OPENKAI_RETURN_IF_NULL(pB, -1);

		int result = -1;

		if (modbus_set_slave(m_pMb, iSlave) == 0)
		{
			result = modbus_write_registers(m_pMb, addr, nRegister, pB);
			if (result == -1)
			{
				m_iErr++;
				LOG_I("Modbus_write_registers (10) failed: " + string(modbus_strerror(errno)));
			}
		}

		modbus_flush(m_pMb);

		return result;
	}

	int w_Modbus::sendRawRequest(uint8_t *pB, int nB)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		OPENKAI_RETURN_IF(!checkLocked(), -1);
		OPENKAI_RETURN_IF_NULL(pB, -1);

		const int result = modbus_send_raw_request(m_pMb, pB, nB);
		if (result == -1)
		{
			m_iErr++;
			LOG_I("Modbus_send_raw_request failed: " + string(modbus_strerror(errno)));
		}

		modbus_flush(m_pMb);

		return result;
	}

	int w_Modbus::sendRawRequest(int iSlave, uint8_t *pB, int nB)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		OPENKAI_RETURN_IF(!checkLocked(), -1);
		OPENKAI_RETURN_IF_NULL(pB, -1);

		int result = -1;

		if (modbus_set_slave(m_pMb, iSlave) == 0)
		{
			result = modbus_send_raw_request(m_pMb, pB, nB);
			if (result == -1)
			{
				m_iErr++;
				LOG_I("Modbus_send_raw_request failed: " + string(modbus_strerror(errno)));
			}
		}

		modbus_flush(m_pMb);

		return result;
	}

	bool w_Modbus::validConfigLocked(void)
	{
		IF_Le_F(m_type != "RTU" && m_type != "TCP", "Modbus type must be RTU or TCP");
		IF_Le_F(m_nErrReconnect < 0, "Modbus error threshold must be nonnegative");
		IF_Le_F(m_tOutUSec >= 1000000 || (m_tOutSec == 0 && m_tOutUSec == 0),
		        "Invalid Modbus response timeout");
		if (m_type == "RTU")
		{
			IF_Le_F(m_rtuPort.empty() || m_rtuBaud <= 0, "Invalid Modbus RTU port or baud rate");
			IF_Le_F(m_rtuParity != "N" && m_rtuParity != "E" && m_rtuParity != "O",
			        "Modbus RTU parity must be N, E or O");
			IF_Le_F(m_rtuDataBits < 5 || m_rtuDataBits > 8, "Invalid Modbus RTU data bits");
			IF_Le_F(m_rtuStopBits != 1 && m_rtuStopBits != 2, "Invalid Modbus RTU stop bits");
		}
		else
		{
			IF_Le_F(m_tcpAddr.empty() || m_tcpPort < 1 || m_tcpPort > 65535,
			        "Invalid Modbus TCP address or port");
		}
		return true;
	}

	bool w_Modbus::openLocked(void)
	{
		OPENKAI_RETURN_IF(m_bOpened, true);
		IF_F(!validConfigLocked());

		if (m_type == "RTU")
		{
			m_pMb = modbus_new_rtu(m_rtuPort.c_str(), m_rtuBaud, m_rtuParity[0],
				m_rtuDataBits, m_rtuStopBits);
		}
		else
		{
			m_pMb = modbus_new_tcp(m_tcpAddr.c_str(), m_tcpPort);
		}

		if (!m_pMb)
		{
			LOG_E("Cannot create the libmodbus context: " + string(modbus_strerror(errno)));
			return false;
		}
		modbus_set_debug(m_pMb, m_bModbusDebug);
		if (modbus_set_response_timeout(m_pMb, m_tOutSec, m_tOutUSec) != 0)
		{
			LOG_E("Modbus set response timeout failed: " + string(modbus_strerror(errno)));
			closeLocked();
			return false;
		}
		if (modbus_connect(m_pMb) != 0)
		{
			LOG_E("Modbus connection failed: " + string(modbus_strerror(errno)));
			closeLocked();
			return false;
		}
		m_bOpened = true;
		m_iErr = 0;
		return true;
	}

	void w_Modbus::closeLocked(void)
	{
		if (m_pMb)
		{
			modbus_close(m_pMb);
			modbus_free(m_pMb);
			m_pMb = nullptr;
		}
		m_bOpened = false;
		m_iErr = 0;
	}

	bool w_Modbus::checkLocked(void)
	{
		return m_pMb && m_bOpened && w_ModuleBase::check();
	}

	void w_Modbus::update(void)
	{
		while (m_pT->bRun())
		{
			bool retry = false;
			{
				std::lock_guard<std::mutex> lock(m_mutex);
				if (m_bConnectRequested)
				{
					if (m_bOpened && m_iErr > m_nErrReconnect)
					{
						closeLocked();
						retry = true;
					}
					else if (!m_bOpened)
					{
						retry = !openLocked();
					}
				}
			}
			if (retry)
			{
				m_pT->sleepT(kNsPerSec);
			}
			else
			{
				m_pT->autoFPS();
			}
		}
	}

}
