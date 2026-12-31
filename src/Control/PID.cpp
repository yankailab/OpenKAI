// PIDctrl.cpp
// Created on: May 18, 2018
// Author: yankai

#include "PID.h"

namespace kai
{

	PID::PID()
	{
		m_vRin = Vector2f(-FLT_MAX, FLT_MAX);
		m_vRout = Vector2f(-FLT_MAX, FLT_MAX);
		reset();
	}

	PID::~PID()
	{
	}

	bool PID::loadConfig(void)
	{
		IF_F(!this->Base::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "p", m_p);
		jKv(config, "i", m_i);
		jKv(config, "iMax", m_iMax);
		jKv(config, "d", m_d);

		jKv<float>(config, "vRin", m_vRin);
		jKv<float>(config, "vRout", m_vRout);

		return true;
	}

	bool PID::saveConfig(bool bExport)
	{
		IF_F(!Base::saveConfig(false));

		json &config = *m_pJ;
		config["p"] = m_p;
		config["i"] = m_i;
		config["iMax"] = m_iMax;
		config["d"] = m_d;
		config["vRin"] = {m_vRin.x(), m_vRin.y()};
		config["vRout"] = {m_vRout.x(), m_vRout.y()};

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	float PID::update(float input, float sp, float dT)
	{
		float ovdT = 0.0;
		if (dT != 0.0)
		{
			ovdT = 1.0 / dT;
		}

		m_vVar = std::clamp(input, m_vRin.x(), m_vRin.y());
		m_vSetPoint = sp;

		m_eOld = m_e;
		m_e = m_vSetPoint - m_vVar;
		m_eI += m_e * dT;

		// P,I,D should be of the same symbol
		float output =
		    m_p * m_e + m_d * (m_e - m_eOld) * ovdT + constrain(m_i * m_eI, -m_iMax, m_iMax);

		m_vOut = std::clamp(output, m_vRout.x(), m_vRout.y());
		return m_vOut;
	}

	double PID::output(void)
	{
		return m_vOut;
	}

	void PID::console(void *pConsole)
	{
		NULL_(pConsole);
		this->Base::console(pConsole);

		(static_cast<w_Console *>(pConsole))
		    ->addMsg("P=" + f2str(m_p) + ", I=" + f2str(m_i) + ", iMax=" + f2str(m_iMax) +
		                 ", D=" + f2str(m_d),
		             1);
		(static_cast<w_Console *>(pConsole))
		    ->addMsg("v=" + f2str(m_vVar) + ", sp=" + f2str(m_vSetPoint) + ", vO=" + f2str(m_vOut),
		             1);
	}

	void PID::reset(void)
	{
		m_vVar = 0.0;
		m_vSetPoint = 0.0;
		m_e = 0.0;
		m_eOld = 0.0;
		m_eI = 0.0;

		m_vOut = 0.0;
	}

	float PID::getP(void)
	{
		return m_p;
	}

	void PID::setP(float p)
	{
		m_p = p;
	}

	float PID::getI(void)
	{
		return m_i;
	}

	void PID::setI(float i)
	{
		m_i = i;
	}

	float PID::getImax(void)
	{
		return m_iMax;
	}

	void PID::setImax(float iMax)
	{
		m_iMax = iMax;
	}

	float PID::getD(void)
	{
		return m_d;
	}

	void PID::setD(float d)
	{
		m_d = d;
	}

	Vector2f PID::getRangeIn(void)
	{
		return m_vRin;
	}

	void PID::setRangeIn(const Vector2f &vRin)
	{
		m_vRin = vRin;
	}

	Vector2f PID::getRangeOut(void)
	{
		return m_vRout;
	}

	void PID::setRangeOut(const Vector2f &vRout)
	{
		m_vRout = vRout;
	}

}
