// w_FileBase.cpp
// Created on: Oct 16, 2017
// Author: yankai

#include "w_FileBase.h"

namespace kai
{

	w_FileBase::w_FileBase()
	{
	}

	w_FileBase::~w_FileBase()
	{
		m_vExt.clear();
	}

	bool w_FileBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "vExt", m_vExt);

		return true;
	}

	bool w_FileBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["vExt"] = m_vExt;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_FileBase::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_FileBase::createDir(const string &dir)
	{
		string cmd;
		cmd = "mkdir " + dir;
		system(cmd.c_str());

		return true;

		// cmd = "mkdir /media/usb";
		// system(cmd.c_str());
		// cmd = "mount /dev/sda1 /media/usb";
		// system(cmd.c_str());
	}

	bool w_FileBase::removeDir(const string &dir)
	{
		string cmd;
		cmd = "rm -r " + dir;
		system(cmd.c_str());

		return true;
	}

	string w_FileBase::getFirstSubDir(const string &baseDir)
	{
		DIR *pDir = opendir(baseDir.c_str());
		if (!pDir)
		{
			return "";
		}

		struct dirent *dir;
		string subdir = "";
		while ((dir = readdir(pDir)) != nullptr)
		{
			IF_CONT(dir->d_name[0] == '.');
			IF_CONT(dir->d_type != kDirTypeFolder);

			subdir = baseDir + string(dir->d_name);
			subdir = checkDirName(subdir);
			break;
		}

		closedir(pDir);
		return subdir;
	}

	bool w_FileBase::getDirFileList(const string &dir, vector<string> *pvFile,
	                                vector<string> *pvExt)
	{
		NULL_F(pvFile);
		DIR *pDir = opendir(dir.c_str());
		NULL_F(pDir);

		struct dirent *dirE;
		std::ifstream ifs;
		while ((dirE = readdir(pDir)) != nullptr)
		{
			IF_CONT(dirE->d_name[0] == '.');

			string path = dir + dirE->d_name;
			if (dirE->d_type == kDirTypeFolder)
			{
				path = checkDirName(path);
				getDirFileList(path, pvFile, pvExt);
				continue;
			}

			// filter extension
			if (pvExt)
			{
				if (!pvExt->empty())
				{
					IF_CONT(!bExtension(path, *pvExt));
				}
			}

			// verify can be opened
			ifs.open(path.c_str(), std::ios::in);
			IF_CONT(!ifs);
			ifs.close();

			pvFile->push_back(path);
		}

		closedir(pDir);
		return true;
	}

	string w_FileBase::getExtension(const string &fName)
	{
		const size_t extPos = fName.find_last_of('.');
		if (extPos == std::string::npos)
		{
			return "";
		}

		string ext = fName.substr(extPos);
		transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

		return ext;
	}

	bool w_FileBase::bExtension(const string &fName, const vector<string> &vExt)
	{
		string ext = getExtension(fName);
		for (const string &e : vExt)
		{
			OPENKAI_RETURN_IF(e == ext, true);
		}

		return false;
	}

	void w_FileBase::update(void)
	{
	}

}
