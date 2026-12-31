// w_FileBase.h
// Created on: Oct 16, 2017
// Author: yankai

#ifndef OPENKAI_FILE_W_FILE_BASE_H
#define OPENKAI_FILE_W_FILE_BASE_H

#include "../Base/w_ModuleBase.h"

#include <string>
#include <vector>

constexpr int kDirTypeFile = 0x8;
constexpr int kDirTypeFolder = 0x4;

namespace kai
{

	class w_FileBase : public w_ModuleBase
	{
	public:
		w_FileBase();
		~w_FileBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;

		bool createDir(const string &dir);
		bool removeDir(const string &dir);
		string getFirstSubDir(const string &baseDir);
		bool getDirFileList(const string &dir, vector<string> *pvFile,
		                    vector<string> *pvExt = nullptr);
		string getExtension(const string &fName);
		bool bExtension(const string &fName, const vector<string> &vExt);

	private:
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_FileBase *>(pInstance))->update();
			return nullptr;
		}

	protected:
		vector<string> m_vExt;
	};
}
#endif
