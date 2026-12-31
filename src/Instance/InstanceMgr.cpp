#include "InstanceMgr.h"
#include "Modules.h"
#include "DataObjects.h"

namespace kai
{

	InstanceMgr::InstanceMgr(void)
	{
	}

	InstanceMgr::~InstanceMgr(void)
	{
		cleanAll();
	}

	bool InstanceMgr::loadJsonFiles(const string &fName)
	{
		IF_Le_F(!m_vModules.empty(), "Cannot reload JSON files while modules exist");

		JsonCfg jCfg;
		IF_F(!jCfg.readFromFile(fName));

		m_vJcfg.clear();
		m_vJcfg.push_back(jCfg);

		const json *pJapp = jK(*jCfg.getJson(), "APP");
		OPENKAI_RETURN_IF(!pJapp || !pJapp->is_object(), true);

		vector<string> vJsonFiles;
		jKv(*pJapp, "vInclude", vJsonFiles);
		for (string f : vJsonFiles)
		{
			JsonCfg jCi;
			IF_CONT(!jCi.readFromFile(f));

			m_vJcfg.push_back(jCi);
		}

		return true;
	}

	bool InstanceMgr::createAll(void)
	{
		for (size_t configIdx = 0; configIdx < m_vJcfg.size(); configIdx++)
		{
			JsonCfg *pJc = &m_vJcfg[configIdx];
			json *pJs = pJc->getJson();

			for (auto it = pJs->begin(); it != pJs->end(); it++)
			{
				json *pJ = &it.value();
				IF_CONT(!pJ->is_object());

				string instanceName = it.key();
				if (instanceName.empty())
				{
					LOG_E("Module name is empty");
					continue;
				}

				bool bON = true;
				jKv(*pJ, "bON", bON);
				if (!bON)
				{
					LOG_I("Module disabled: " + instanceName);
					continue;
				}

				string type = "module";
				jKv(*pJ, "type", type);

				if (type == "module")
				{
					addModule(instanceName, pJc, pJ);
				}
				else if (type == "dataObject")
				{
					addDataObject(instanceName, pJc, pJ);
				}
			}
		}

		return true;
	}

	bool InstanceMgr::initAll(void)
	{
		for (d_DataObjBase *pD : m_vDataStreams)
		{
			if (!pD->loadConfig())
			{
				LOG_E(pD->getName() + ".loadConfig() failed");
				return false;
			}

			LOG_I("Initialized: " + pD->getName());
		}

		for (w_ModuleBase *pM : m_vModules)
		{
			if (!pM->loadConfig())
			{
				LOG_E(pM->getName() + ".loadConfig() failed");
				return false;
			}

			LOG_I("Initialized: " + pM->getName());
		}

		return true;
	}

	bool InstanceMgr::linkAll(void)
	{
		for (w_ModuleBase *pM : m_vModules)
		{
			if (!pM->link(this))
			{
				LOG_E(pM->getName() + ".link() failed");
				return false;
			}

			LOG_I("Linked: " + pM->getName());
		}

		return true;
	}

	bool InstanceMgr::startAll(void)
	{
		for (w_ModuleBase *pM : m_vModules)
		{
			if (!pM->start())
			{
				LOG_E(pM->getName() + ".start() failed");
				return false;
			}

			LOG_I("Started: " + pM->getName());
		}

		return true;
	}

	void InstanceMgr::pauseAll(void)
	{
		for (w_ModuleBase *pM : m_vModules)
		{
			pM->pause();
		}
	}

	void InstanceMgr::resumeAll(void)
	{
		for (w_ModuleBase *pM : m_vModules)
		{
			pM->resume();
		}
	}

	void InstanceMgr::stopAll(void)
	{
		for (w_ModuleBase *pM : m_vModules)
		{
			pM->stop();
		}

		// TODO
	}

	void InstanceMgr::waitForComplete(void)
	{
		// TODO: temporal impl
		while (!bComplete())
		{
			sleep(1);
		}
	}

	bool InstanceMgr::bComplete(void)
	{
		// TODO: temporal impl
		return false;
	}

	void InstanceMgr::cleanAll(void)
	{
		for (w_ModuleBase *pM : m_vModules)
		{
			DEL(pM);
		}
		m_vModules.clear();

		for (d_DataObjBase *pD : m_vDataStreams)
		{
			DEL(pD);
		}
		m_vDataStreams.clear();
	}

	bool InstanceMgr::addModule(const string &name, JsonCfg *pJc, json *pJ)
	{
		IF_Le_F(findModule(name), "Module already existed: " + name);

		string className = "";
		jKv(*pJ, "class", className);

		IF_Le_F(className.empty(), "Class name is empty: " + name);

		Modules md;
		w_ModuleBase *pM = md.createInstance(className);
		IF_Le_F(pM == nullptr, "Instance not created: " + name);

		pM->setName(name);
		pM->setConfig(pJc, pJ);
		m_vModules.push_back(pM);

		LOG_I("Module instance created: " + name);
		return true;
	}

	bool InstanceMgr::addDataObject(const string &name, JsonCfg *pJc, json *pJ)
	{
		IF_Le_F(findDataObject(name), "Data stream already existed: " + name);

		string className = "";
		jKv(*pJ, "class", className);

		IF_Le_F(className.empty(), "Class name is empty: " + name);

		DataObjects ds;
		d_DataObjBase *pD = ds.createInstance(className);
		IF_Le_F(pD == nullptr, "Data stream not created: " + name);

		pD->setName(name);
		pD->setConfig(pJc, pJ);
		m_vDataStreams.push_back(pD);

		LOG_I("Data stream instance created: " + name);
		return true;
	}

	void *InstanceMgr::findModule(const string &name)
	{
		IF_N(name.empty());

		for (w_ModuleBase *pM : m_vModules)
		{
			OPENKAI_RETURN_IF(name == pM->getName(), pM);
		}

		return nullptr;
	}

	void *InstanceMgr::findDataObject(const string &name)
	{
		IF_N(name.empty());

		for (d_DataObjBase *pD : m_vDataStreams)
		{
			OPENKAI_RETURN_IF(name == pD->getName(), pD);
		}

		return nullptr;
	}

	JsonCfg *InstanceMgr::findJsonCfg(const string &name)
	{
		for (size_t i = 0; i < m_vJcfg.size(); i++)
		{
			JsonCfg *pJc = &m_vJcfg[i];
			const json *pJ = jK(*pJc->getJson(), name);

			if (pJ && pJ->is_object())
			{
				return pJc;
			}
		}

		return nullptr;
	}

	json *InstanceMgr::findJson(const string &name)
	{
		for (size_t i = 0; i < m_vJcfg.size(); i++)
		{
			JsonCfg *pJc = &m_vJcfg[i];
			json *pJ = jK(*pJc->getJson(), name);

			if (pJ && pJ->is_object())
			{
				return pJ;
			}
		}

		return nullptr;
	}

	bool InstanceMgr::addExternalModule(void *pModule, const string &name)
	{
		NULL_F(pModule);

		IF_Le_F(findModule(name), "Module already existed: " + name);
		JsonCfg *pJc = findJsonCfg(name);
		IF_Le_F(!pJc, "Module not found in JSON: " + name);

		w_ModuleBase *pM = static_cast<w_ModuleBase *>(pModule);
		pM->setName(name);
		pM->setConfig(pJc, jK(*pJc->getJson(), name));
		m_vModules.push_back(pM);

		LOG_I("Added: " + name);
		return true;
	}

	bool InstanceMgr::bStdErr(void)
	{
		const json *pJ = findJson("APP");
		OPENKAI_RETURN_IF(!pJ, true);

		bool bStdErr = true;
		jKv(*pJ, "bStdErr", bStdErr);
		return bStdErr;
	}

	string InstanceMgr::getName(void)
	{
		return m_name;
	}

}
