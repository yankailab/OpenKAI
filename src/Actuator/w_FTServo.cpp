#include "w_FTServo.h"

#include <cerrno>
#include <cmath>
#include <poll.h>

namespace kai
{

	void w_FTServo::Serial::disconnect(void)
	{
		if (fd >= 0)
		{
			::close(fd);
			fd = -1;
		}
		txBufLen = 0;
	}

	int w_FTServo::Serial::readSCS(unsigned char *pData, int nBytes)
	{
		return readSCS(pData, nBytes, IOTimeOut);
	}

	int w_FTServo::Serial::readSCS(unsigned char *pData, int nBytes, unsigned long timeoutMs)
	{
		const uint64_t deadline = getTns() + timeoutMs * kNsPerMs;
		int nRead = 0;
		while (fd >= 0 && nRead < nBytes)
		{
			const uint64_t now = getTns();
			if (now >= deadline)
			{
				break;
			}
			pollfd descriptor = {fd, POLLIN, 0};
			const int remainingMs = static_cast<int>((deadline - now + kNsPerMs - 1) / kNsPerMs);
			const int ready = ::poll(&descriptor, 1, remainingMs);
			if (ready < 0 && errno == EINTR)
			{
				continue;
			}
			if (ready <= 0 || (descriptor.revents & (POLLERR | POLLHUP | POLLNVAL)))
			{
				break;
			}
			const int count = ::read(fd, pData + nRead, nBytes - nRead);
			if (count < 0 && (errno == EINTR || errno == EAGAIN))
			{
				continue;
			}
			if (count <= 0)
			{
				break;
			}
			nRead += count;
		}
		return nRead;
	}

	w_FTServo::w_FTServo()
	{
		m_id = 1;
		m_mode = 0;
		m_position.m_vRange = Vector2f(0, 4095);
		m_position.m_vErr = 10;
		m_speed.m_vRange = Vector2f(-32767, 32767);
		m_speed.m_vTarget = 1000;
		m_acceleration.m_vRange = Vector2f(0, 255);
		m_acceleration.m_vTarget = 50;
	}

	w_FTServo::~w_FTServo()
	{
		stop();
	}

	bool w_FTServo::loadConfig(void)
	{
		stop();
		m_bfSet.clearAll();
		m_bfStatus.clearAll();
		if (!w_ActuatorBase::loadConfig())
		{
			return false;
		}
		const json &config = *m_pJ;
		jKv(config, "port", m_port);
		jKv(config, "baud", m_baud);
		if (m_port.empty() || m_id < 0 || m_id > 253 || (m_mode != 0 && m_mode != 1))
		{
			LOG_E("w_FTServo requires port, ID in [0,253], and mode 0 (position) or 1 (wheel)");
			return false;
		}
		// SCSerial::begin silently falls back to 115200 for unsupported rates.
		if (m_baud != 9600 && m_baud != 19200 && m_baud != 38400 &&
			m_baud != 57600 && m_baud != 115200 && m_baud != 500000 && m_baud != 1000000)
		{
			LOG_E("Unsupported FTServo_Linux baud rate");
			return false;
		}
		for (ACTUATOR_V *pValue : {&m_position, &m_speed, &m_acceleration})
		{
			if (!pValue->m_vRange.allFinite() || pValue->m_vRange.x() > pValue->m_vRange.y() ||
			    !std::isfinite(pValue->m_vTarget))
			{
				LOG_E("Invalid w_FTServo command range or target");
				return false;
			}
			pValue->setTarget(pValue->m_vTarget);
		}
		if (m_bfSet.readBit(actuator_setID))
		{
			LOG_E("w_FTServo ID selects an existing servo; ID programming is not supported");
			return false;
		}
		return true;
	}

	bool w_FTServo::saveConfig(bool bExport)
	{
		if (!w_ActuatorBase::saveConfig(false))
		{
			return false;
		}
		(*m_pJ)["port"] = m_port;
		(*m_pJ)["baud"] = m_baud;
		return !bExport || m_pJcfg->saveToFile();
	}

	bool w_FTServo::start(void)
	{
		return m_pT && m_pT->startThread(getUpdate, this);
	}

	void w_FTServo::stop(void)
	{
		// Shutdown must work even if the serial port has never opened.
		if (m_pT)
		{
			m_pT->join();
		}
		close();
	}

	bool w_FTServo::check(void)
	{
		return m_bOpened && w_ActuatorBase::check();
	}

	void w_FTServo::console(void *pConsole)
	{
		if (!pConsole)
		{
			return;
		}
		w_ActuatorBase::console(pConsole);
		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("w_FTServo " + m_port + " @ " + i2str(m_baud) +
			", opened=" + i2str(m_bOpened) +
		               ", mode=" + i2str(m_activeMode) +
			", torque=" + i2str(m_bTorque) +
		               ", status=" + i2str(m_status) + ", error=" + i2str(m_error),
		           1);
	}

	bool w_FTServo::open(void)
	{
		if (m_bOpened)
		{
			return true;
		}
		if (!m_servo.begin(m_baud, m_port.c_str()))
		{
			m_servo.disconnect();
			return false;
		}
		m_bOpened = true;
		m_activeMode = -1;
		m_ieReadStatus.reset();
		m_ieSendCMD.reset();
		return true;
	}

	void w_FTServo::close(void)
	{
		if (m_bOpened)
		{
			m_servo.EnableTorque(m_id, 0);
		}
		m_servo.disconnect();
		m_bOpened = false;
		m_bTorque = false;
		m_bMoveSent = false;
		m_activeMode = -1;
		m_bfStatus.clear(actuator_powered);
		m_bfStatus.clear(actuator_ready);
		m_bfStatus.clear(actuator_moving);
		m_bfStatus.clear(actuator_complete);
	}

	bool w_FTServo::commandOK(int result)
	{
		m_status = m_servo.getState();
		m_error = m_servo.getLastError();
		if (result <= 0 || m_status != 0 || m_error != 0)
		{
			m_bfStatus.set(actuator_alarm);
			m_bfStatus.clear(actuator_ready);
			return false;
		}
		return true;
	}

	bool w_FTServo::readStatus(void)
	{
		if (!check() || !commandOK(m_servo.FeedBack(m_id)))
		{
			return false;
		}
		// Decode only a complete successful packet, including signed values.
		m_position.set(m_servo.ReadPos(-1));
		m_speed.set(m_servo.ReadSpeed(-1));
		m_current.set(m_servo.ReadCurrent(-1));
		m_bfStatus.clear(actuator_alarm);
		m_bfSet.clear(actuator_clearAlarm);
		if (m_activeMode >= 0)
		{
			m_bfStatus.set(actuator_ready);
		}
		m_bfStatus.clear(actuator_moving);
		if (m_servo.ReadMove(-1))
		{
			m_bfStatus.set(actuator_moving);
		}
		m_bfStatus.clear(actuator_complete);
		if (m_activeMode == 0 && m_position.bComplete())
		{
			m_bfStatus.set(actuator_complete);
		}
		return true;
	}

	bool w_FTServo::updateMove(void)
	{
		if (!check() || (m_mode != 0 && m_mode != 1))
		{
			return false;
		}
		if (m_activeMode != m_mode || m_bfSet.readBit(actuator_setMode))
		{
			if (!commandOK(m_servo.EnableTorque(m_id, 0)))
			{
				return false;
			}
			m_bTorque = false;
			m_bMoveSent = false;
			m_bfStatus.clear(actuator_powered);
			const int result = m_mode == 0 ? m_servo.ServoMode(m_id) : m_servo.WheelMode(m_id);
			if (!commandOK(result))
			{
				return false;
			}
			m_activeMode = m_mode;
			m_bfSet.clear(actuator_setMode);
		}

		const bool bPower = m_bfSet.readBit(actuator_power);
		if (bPower != m_bTorque)
		{
			// Replace any old hardware goal before torque is enabled.
			if (bPower && !stopMove())
			{
				return false;
			}
			if (!commandOK(m_servo.EnableTorque(m_id, bPower ? 1 : 0)))
			{
				return false;
			}
			m_bTorque = bPower;
			m_bMoveSent = false;
			m_bfStatus.clear(actuator_powered);
			if (bPower)
			{
				m_bfStatus.set(actuator_powered);
			}
		}
		if (!bPower)
		{
			return true;
		}
		const bool bMove =
		    m_bfSet.readBit(actuator_move) || (m_mode == 0 && m_bfSet.readBit(actuator_gotoOrigin));
		if (!bMove)
		{
			if (m_bMoveSent && !stopMove())
			{
				return false;
			}
			m_bMoveSent = false;
			return true;
		}

		for (ACTUATOR_V *pValue : {&m_position, &m_speed, &m_acceleration})
		{
			if (!std::isfinite(pValue->getTarget()))
			{
				return false;
			}
			pValue->setTarget(pValue->getTarget());
		}
		const s16 position =
		    static_cast<s16>(std::clamp(m_position.getTarget(), -32767.0f, 32767.0f));
		const s16 speed = static_cast<s16>(std::clamp(m_speed.getTarget(), -32767.0f, 32767.0f));
		const u8 accel = static_cast<u8>(std::clamp(m_acceleration.getTarget(), 0.0f, 255.0f));
		const int result = m_mode == 0
		        ? m_servo.WritePosEx(m_id, position, static_cast<u16>(std::abs(speed)), accel)
		        : m_servo.WriteSpe(m_id, speed, accel);
		if (!commandOK(result))
		{
			return false;
		}
		m_bMoveSent = true;
		setLastCmdTime();
		// Consume the one-shot origin request into normal movement, so a later
		// move(false) can stop it using the shared actuator flag.
		if (m_mode == 0 && m_bfSet.readBit(actuator_gotoOrigin, true))
		{
			m_bfSet.set(actuator_move);
		}
		return true;
	}

	bool w_FTServo::stopMove(void)
	{
		if (m_activeMode == 1)
		{
			return commandOK(m_servo.WriteSpe(m_id, 0, 0));
		}
		if (!readStatus())
		{
			return false;
		}
		return commandOK(m_servo.WritePosEx(m_id, static_cast<s16>(m_position.get()), 0, 0));
	}

	void w_FTServo::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			if (!m_pT->bRun())
			{
				break;
			}
			if (!open())
			{
				LOG_E("Cannot open w_FTServo port: " + m_port);
				m_pT->sleepT(kNsPerSec);
				continue;
			}
			const uint64_t now = getTns();
			if ((m_ieReadStatus.update(now) && !readStatus()) ||
			    (m_ieSendCMD.update(now) && !updateMove()))
			{
				LOG_E("w_FTServo communication/command failed, status=" + i2str(m_status) +
				      ", error=" + i2str(m_error));
				m_bfStatus.set(actuator_alarm);
				close();
				m_pT->sleepT(kNsPerSec);
			}
		}
		close();
	}

}
