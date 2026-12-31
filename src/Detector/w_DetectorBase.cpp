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
		const json &j = *m_pJ;

		// model
		jKv(j, "fModel", m_fModel);
		jKv(j, "fWeight", m_fWeight);
		jKv(j, "fMean", m_fMean);
		jKv(j, "fClass", m_fClass);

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
			jKv(j, "vClass", m_vClass);
		}

		return true;
	}

	bool w_DetectorBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &j = *m_pJ;
		j["fModel"] = m_fModel;
		j["fWeight"] = m_fWeight;
		j["fMean"] = m_fMean;
		j["fClass"] = m_fClass;
		j["vClass"] = m_vClass;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_DetectorBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &j = *m_pJ;

		string n;

		n = "";
		jKv(j, "d_RGBFrameIn", n);
		m_pRGBin = dynamic_cast<d_RGBFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(m_pRGBin == nullptr, "d_RGBFrameIn not found: " + n);

		n = "";
		jKv(j, "d_BBoxStreamOut", n);
		m_pBBout =
		    dynamic_cast<d_BBoxStream *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(m_pBBout == nullptr, "d_BBoxStreamOut not found: " + n);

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
