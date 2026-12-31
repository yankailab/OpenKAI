// Created on: Sept 28, 2016
// Author: yankai
#include "w_DetectorBase.h"

namespace kai
{

	w_DetectorBase::w_DetectorBase()
	{
	}

	w_DetectorBase::~w_DetectorBase()
	{
	}

	bool w_DetectorBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		// model
		jKv(config, "fModel", m_fModel);
		jKv(config, "fWeight", m_fWeight);
		jKv(config, "fMean", m_fMean);
		jKv(config, "fClass", m_fClass);

		// statistics
		if (!m_fClass.empty())
		{
			std::ifstream ifs(m_fClass.c_str());
			IF_F(!ifs.is_open());

			m_vClass.clear();
			string line;
			while (std::getline(ifs, line))
			{
				m_vClass.push_back(line);
			}

			ifs.close();
		}
		else
		{
			jKv(config, "vClass", m_vClass);
		}

		return true;
	}

	bool w_DetectorBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["fModel"] = m_fModel;
		config["fWeight"] = m_fWeight;
		config["fMean"] = m_fMean;
		config["fClass"] = m_fClass;
		config["vClass"] = m_vClass;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_DetectorBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName;

		instanceName = "";
		jKv(config, "d_RGBFrameIn", instanceName);
		m_pRGBin = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(m_pRGBin == nullptr, "d_RGBFrameIn not found: " + instanceName);

		instanceName = "";
		jKv(config, "d_BBoxStreamOut", instanceName);
		m_pBBout =
		    dynamic_cast<d_BBoxStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(m_pBBout == nullptr, "d_BBoxStreamOut not found: " + instanceName);

		return true;
	}

	bool w_DetectorBase::check(void)
	{
		NULL_F(m_pRGBin);
		NULL_F(m_pBBout);

		return this->w_ModuleBase::check();
	}

	void w_DetectorBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		// w_Console *pC = (w_Console *)pConsole;
	}

	bool w_DetectorBase::loadModel(void)
	{
		return true;
	}

	int w_DetectorBase::getClassIdx(string &className)
	{
		for (size_t i = 0; i < m_vClass.size(); i++)
		{
			if (m_vClass[i] == className)
			{
				return static_cast<int>(i);
			}
		}

		return -1;
	}

	string w_DetectorBase::getClassName(int iClass)
	{
		if (iClass < 0)
		{
			return "";
		}
		if (static_cast<size_t>(iClass) >= m_vClass.size())
		{
			return "";
		}

		return m_vClass[iClass];
	}

}
