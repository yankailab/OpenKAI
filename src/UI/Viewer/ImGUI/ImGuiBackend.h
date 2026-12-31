/*
 * ImGuiBackend.h
 *
 *  Created on: Jun 4, 2026
 *      Author: Codex
 */

#ifndef OPENKAI_UI_VIEWER_IM_GUI_IM_GUI_BACKEND_H
#define OPENKAI_UI_VIEWER_IM_GUI_IM_GUI_BACKEND_H

#include <string>

namespace kai
{
	class ImGuiBackend
	{
	public:
		virtual ~ImGuiBackend() {}

		virtual bool init(const std::string &title, int w, int h, bool bFullScreen) = 0;
		virtual void shutdown(void) = 0;
		virtual bool bClose(void) const = 0;
		virtual void beginFrame(void) = 0;
		virtual void endFrame(const float clearCol[4]) = 0;
		virtual void getFramebufferSize(int *pW, int *pH) const = 0;
	};

	ImGuiBackend *createImGUIbackend(void);
	const char *getImGUIbackendName(void);
}

#endif
