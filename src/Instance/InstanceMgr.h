#ifndef OPENKAI_INSTANCE_INSTANCE_MGR_H
#define OPENKAI_INSTANCE_INSTANCE_MGR_H

#include "../DataObject/d_DataObjBase.h"
#include "JsonCfg.h"

#include <string>
#include <vector>

namespace kai
{
	class w_ModuleBase;

	class InstanceMgr
	{
	public:
		InstanceMgr(void);
		~InstanceMgr(void);

		bool loadJsonFiles(const string &fName);

		bool createAll(void);
		bool initAll(void);
		bool linkAll(void);
		bool startAll(void);
		void pauseAll(void);
		void resumeAll(void);
		void stopAll(void);

		void waitForComplete(void);
		bool bComplete(void);
		void cleanAll(void);

		bool addModule(const string &name, JsonCfg *pJc, json *pJ);
		bool addDataObject(const string &name, JsonCfg *pJc, json *pJ);

		void *findModule(const string &name);
		void *findDataObject(const string &name);
		JsonCfg *findJsonCfg(const string &name);
		json *findJson(const string &name);

		bool addExternalModule(void *pModule, const string &name);

		bool bStdErr(void);
		string getName(void);

	protected:
		string m_name = "InstanceMgr";
		bool m_bLog = true;

		vector<JsonCfg> m_vJcfg; // correspondent to each .json file
		vector<w_ModuleBase *> m_vModules; // hold flat from all the .json files
		vector<d_DataObjBase *> m_vDataStreams;
	};

}
#endif
