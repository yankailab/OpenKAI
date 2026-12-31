/*
 * w_RGBBase.cpp
 *
 *  Created on: Aug 22, 2015
 *      Author: yankai
 */

#include "w_RGBBase.h"

namespace kai
{

	w_RGBBase::w_RGBBase()
	{
	}

	w_RGBBase::~w_RGBBase()
	{
	}

	bool w_RGBBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &j = *m_pJ;

		jKv(j, "devURI", m_devURI);
		jKv(j, "devFPS", m_devFPS);
		jKv(j, "bRGB", m_bRGB);
		jKv<int>(j, "vSizeRGB", m_vSizeRGB);

		return true;
	}

	bool w_RGBBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &j = *m_pJ;
		j["devURI"] = m_devURI;
		j["devFPS"] = m_devFPS;
		j["bRGB"] = m_bRGB;
		j["vSizeRGB"] = {m_vSizeRGB.x(), m_vSizeRGB.y()};

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_RGBBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &j = *m_pJ;

		string n = "";
		jKv(j, "d_RGBFrameOut", n);
		m_pRGBout = dynamic_cast<d_RGBFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pRGBout, "d_RGBFrameOut not found: " + n);

		return true;
	}

	bool w_RGBBase::open(void)
	{
		return false;
	}

	bool w_RGBBase::bOpened(void)
	{
		return m_bOpened;
	}

	void w_RGBBase::close(void)
	{
		m_bOpened = false;
	}

	bool w_RGBBase::check(void)
	{
		return w_ModuleBase::check();
	}

	void w_RGBBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);
	}

	void w_RGBBase::jsonCmd(const json &j, void *pJSONbase)
	{
		string cmd;
		IF_(!jKv(j, "cmd", cmd));
	}

}
