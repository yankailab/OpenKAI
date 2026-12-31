// w_Uploader.cpp
// Created on: May 30, 2022
// Author: yankai

#include "w_Uploader.h"

namespace kai
{
	w_Uploader::w_Uploader()
	{
	}

	w_Uploader::~w_Uploader()
	{
	}

	bool w_Uploader::loadConfig(void)
	{
		IF_F(!this->w_FileBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "dir", m_dir);
		m_dir = checkDirName(m_dir);
		jKv(config, "bRemoveAfterUpload", m_bRemoveAfterUpload);
		jKv(config, "method", m_method);
		jKv(config, "url", m_url);
		jKv(config, "cmd", m_cmd);
		jKv(config, "bConfirmCmdResult", m_bConfirmCmdResult);

		if (m_method == uploader_http)
		{
			IF_F(m_httpC.init());
		}

		return true;
	}

	bool w_Uploader::saveConfig(bool bExport)
	{
		IF_F(!w_FileBase::saveConfig(false));

		json &config = *m_pJ;
		config["dir"] = m_dir;
		config["bRemoveAfterUpload"] = m_bRemoveAfterUpload;
		config["method"] = m_method;
		config["url"] = m_url;
		config["cmd"] = m_cmd;
		config["bConfirmCmdResult"] = m_bConfirmCmdResult;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Uploader::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_Uploader::check(void)
	{
		return this->w_FileBase::check();
	}

	void w_Uploader::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_FileBase::console(pConsole);
		IF_(!check());

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("Uploading: " + m_fName);
	}

	bool w_Uploader::addFile(const string &fName)
	{
		IF_F(fName.empty());
		OPENKAI_RETURN_IF(bFileInList(fName), true);

		m_vFiles.push_back(fName);
		return true;
	}

	bool w_Uploader::uploadByCurl(const string &fName)
	{
		string cmd = replace(m_cmd, "[fName]", fName);

		FILE *fp;
		fp = popen(cmd.c_str(), "r");
		if (fp == nullptr)
		{
			LOG_E("Failed to run command: " + cmd);
			return false;
		}

		string strR = "";
		char pResult[1035];
		while (fgets(pResult, sizeof(pResult), fp))
		{
			strR += string(pResult);
		}
		pclose(fp);
		LOG_I(strR);

		bool bR = true;
		if (m_bConfirmCmdResult)
		{
			bR = strR.empty();
		}

		return bR;
	}

	bool w_Uploader::uploadByHttp(const string &url, const string &fName)
	{
		FILE *fp = fopen(fName.c_str(), "r");
		IF_F(!fp);

		const size_t nB = fread(m_pBuf, 1, kUploaderBytes, fp);
		fclose(fp);

		string strEnc = base64_encode(m_pBuf, nB, false);

		// string strDec = base64_decode(strEnc, false);
		// int len = strDec.length();
		// string fOut = fName + ".png";
		// fp = fopen(fOut.c_str(), "w");
		// fwrite(strDec.c_str(), len, 1,fp);
		// fflush(fp);
		// fclose(fp);

		// object o;
		// JO(o, "id", "1");
		// JO(o, "ip", "192.168.1.108");
		// JO(o, "longitude", lf2str(123.456, 10));
		// JO(o, "latitude", lf2str(654.321, 10));
		// JO(o, "img", strEnc);
		// JO(o, "status", (double)3);
		// string jsonStr = picojson::value(o).serialize();

		// m_httpC.postImageInfo(m_url.c_str(), jsonStr.c_str());

		return true;
	}

	bool w_Uploader::bFileInList(const string &fName)
	{
		for (string f : m_vFiles)
		{
			OPENKAI_RETURN_IF(f == fName, true);
		}

		return false;
	}

	void w_Uploader::updateFileList(void)
	{
		vector<string> vFile;
		IF_(!getDirFileList(m_dir, &vFile, &m_vExt));

		for (string f : vFile)
		{
			addFile(f);
		}
	}

	void w_Uploader::updateUpload(void)
	{
		IF_(!check());

		while (!m_vFiles.empty())
		{
			m_fName = m_vFiles.back();

			bool bR;
			switch (m_method)
			{
			case uploader_http:
				bR = uploadByHttp(m_url, m_fName);
				break;

			case uploader_curl:
				bR = uploadByCurl(m_fName);
				break;
			}

			if (bR && m_bRemoveAfterUpload)
			{
				// upload success
				LOG_I("Uploaded: " + m_fName);
				string cmd = "rm " + m_fName;
				system(cmd.c_str());
				m_vFiles.pop_back();
			}

			m_fName = "";
		}
	}

	void w_Uploader::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateFileList();
			updateUpload();
		}
	}

}
