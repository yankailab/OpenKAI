#ifndef OPENKAI_UI_VIEWER_WEB_WEB_ASSETS_H
#define OPENKAI_UI_VIEWER_WEB_WEB_ASSETS_H

#include "../../../Net/HttpServer.h"

#include <filesystem>
#include <string>
#include <system_error>

namespace kai::webviewer
{
	// Viewers live under html/viewer/<name>; share only html/common at /common.
	// Custom standalone web roots may still contain all of their own assets.
	inline HttpServer::Mounts commonAssets(const std::string &webRoot)
	{
		const auto common = std::filesystem::path(webRoot) / "../../common";
		std::error_code error;
		if (std::filesystem::is_directory(common, error))
		{
			return {{"/common", common.string()}};
		}
		return {};
	}
}
#endif
