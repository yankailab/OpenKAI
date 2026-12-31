// w_RGBBase.cpp
// Created on: Aug 22, 2015
// Author: yankai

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
		const json &config = *m_pJ;

		jKv(config, "devURI", m_devURI);
		jKv(config, "devFPS", m_devFPS);
		jKv(config, "bRGB", m_bRGB);
		jKv<int>(config, "vSizeRGB", m_vSizeRGB);

		return true;
	}

	bool w_RGBBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["devURI"] = m_devURI;
		config["devFPS"] = m_devFPS;
		config["bRGB"] = m_bRGB;
		config["vSizeRGB"] = {m_vSizeRGB.x(), m_vSizeRGB.y()};

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_RGBBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "d_RGBFrameOut", instanceName);
		m_pRGBout = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pRGBout, "d_RGBFrameOut not found: " + instanceName);

		return true;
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

	void w_RGBBase::jsonCmd(const json &request, void *pJSONBase)
	{
		string cmd;
		IF_(!jKv(request, "cmd", cmd));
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

}
