// w_Uploader.h
// Created on: May 30, 2022
// Author: yankai

#ifndef OPENKAI_NET_W_UPLOADER_H
#define OPENKAI_NET_W_UPLOADER_H

#include "../File/w_FileBase.h"
#include "../UI/w_Console.h"

#include "base64.h"
#include "HttpClient.h"

#include <cstdint>
#include <string>
#include <vector>

constexpr int kUploaderBytes = 10240000;

namespace kai
{
	enum UPLOADER_METHOD
	{
		uploader_http = 0,
		uploader_curl = 1,
	};

	class w_Uploader : public w_FileBase
	{
	public:
		w_Uploader(void);
		virtual ~w_Uploader() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

		bool addFile(const string &fName);

	protected:
		bool uploadByCurl(const string &fName);
		bool uploadByHttp(const string &url, const string &fName);

		bool bFileInList(const string &fName);
		void updateFileList(void);
		void updateUpload(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Uploader *>(pInstance))->update();
			return nullptr;
		}

	protected:
		string m_dir = "";
		vector<string> m_vFiles;
		string m_fName = "";
		bool m_bRemoveAfterUpload = true;

		UPLOADER_METHOD m_method = uploader_http;
		string m_url = "";
		uint8_t m_pBuf[kUploaderBytes];

		// Curl etc
		string m_cmd = "";
		bool m_bConfirmCmdResult = false;

		// Http
		HttpClient m_httpC;
	};

}
#endif
