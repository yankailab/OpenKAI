// ImGuiBackend.cpp
// Created on: Jun 4, 2026
// Author: Codex

#include "ImGuiBackend.h"
#include "../../../Base/macro.h"

#ifdef OKAI_IMGUI_BACKEND_GLFW
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#if defined(OKAI_IMGUI_RENDERER_OPENGL)
#include <GL/glew.h>
#endif
#include <GLFW/glfw3.h>
#if defined(OKAI_IMGUI_RENDERER_OPENGLES)
#include <GLES3/gl3.h>
#elif !defined(OKAI_IMGUI_RENDERER_OPENGL)
#include <GL/gl.h>
#endif

namespace kai
{
	class ImGuiBackendGLFW : public ImGuiBackend
	{
	public:
		ImGuiBackendGLFW()
		{
		}

		virtual ~ImGuiBackendGLFW() override
		{
			shutdown();
		}

		virtual bool init(const std::string &title, int width, int height,
			bool bFullScreen) override
		{
			shutdown();

			IF_F(!glfwInit());
			m_bGlfwInit = true;

#if defined(OKAI_IMGUI_RENDERER_OPENGLES)
			glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
			glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
			glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
			m_glslVersion = "#version 300 es";
#else
			glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
			glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
			m_glslVersion = "#version 130";
#endif
			glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

			GLFWmonitor *pMonitor = bFullScreen ? glfwGetPrimaryMonitor() : nullptr;
			m_pWin = glfwCreateWindow(width, height, title.c_str(), pMonitor, nullptr);
			if (!m_pWin)
			{
				shutdown();
				return false;
			}

			glfwMakeContextCurrent(m_pWin);
			glfwSwapInterval(1);

#if defined(OKAI_IMGUI_RENDERER_OPENGL)
			glewExperimental = GL_TRUE;
			if (glewInit() != GLEW_OK)
			{
				shutdown();
				return false;
			}
			glGetError();
#endif

			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			m_bImGuiContext = true;
			ImGui::StyleColorsDark();

			if (!ImGui_ImplGlfw_InitForOpenGL(m_pWin, true))
			{
				shutdown();
				return false;
			}
			m_bPlatformInit = true;

			if (!ImGui_ImplOpenGL3_Init(m_glslVersion.c_str()))
			{
				shutdown();
				return false;
			}
			m_bRendererInit = true;

			return true;
		}

		virtual void shutdown(void) override
		{
			if (m_bRendererInit)
			{
				ImGui_ImplOpenGL3_Shutdown();
				m_bRendererInit = false;
			}

			if (m_bPlatformInit)
			{
				ImGui_ImplGlfw_Shutdown();
				m_bPlatformInit = false;
			}

			if (m_bImGuiContext && ImGui::GetCurrentContext())
			{
				ImGui::DestroyContext();
				m_bImGuiContext = false;
			}

			if (m_pWin)
			{
				glfwDestroyWindow(m_pWin);
				m_pWin = nullptr;
			}

			if (m_bGlfwInit)
			{
				glfwTerminate();
				m_bGlfwInit = false;
			}
		}

		virtual bool bClose(void) const override
		{
			return !m_pWin || glfwWindowShouldClose(m_pWin);
		}

		virtual void beginFrame(void) override
		{
			if (!m_pWin)
			{
				return;
			}

			glfwPollEvents();
			ImGui_ImplOpenGL3_NewFrame();
			ImGui_ImplGlfw_NewFrame();
			ImGui::NewFrame();
		}

		virtual void endFrame(const float clearCol[4]) override
		{
			if (!m_pWin)
			{
				return;
			}

			ImGui::Render();

			int width = 0;
			int height = 0;
			glfwGetFramebufferSize(m_pWin, &width, &height);
			glViewport(0, 0, width, height);
			glClearColor(clearCol[0], clearCol[1], clearCol[2], clearCol[3]);
			glClear(GL_COLOR_BUFFER_BIT);
			ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
			glfwSwapBuffers(m_pWin);
		}

		virtual void getFramebufferSize(int *pW, int *pH) const override
		{
			if (!m_pWin)
			{
				return;
			}

			glfwGetFramebufferSize(m_pWin, pW, pH);
		}

	private:
		GLFWwindow *m_pWin = nullptr;
		std::string m_glslVersion;
		bool m_bGlfwInit = false;
		bool m_bImGuiContext = false;
		bool m_bPlatformInit = false;
		bool m_bRendererInit = false;
	};

	ImGuiBackend *createImGuiBackend(void)
	{
		return new ImGuiBackendGLFW();
	}

	const char *getImGuiBackendName(void)
	{
#if defined(OKAI_IMGUI_RENDERER_OPENGLES)
		return "GLFW + OpenGL ES";
#else
		return "GLFW + OpenGL";
#endif
	}
}

#elif defined(OKAI_IMGUI_BACKEND_SDL)
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"
#if defined(OKAI_IMGUI_RENDERER_OPENGL)
#include <GL/glew.h>
#endif
#include <SDL.h>
#if defined(OKAI_IMGUI_RENDERER_OPENGLES)
#include <GLES3/gl3.h>
#elif !defined(OKAI_IMGUI_RENDERER_OPENGL)
#include <GL/gl.h>
#endif

namespace kai
{
	class ImGuiBackendSDL : public ImGuiBackend
	{
	public:
		ImGuiBackendSDL()
		{
		}

		virtual ~ImGuiBackendSDL() override
		{
			shutdown();
		}

		virtual bool init(const std::string &title, int width, int height,
			bool bFullScreen) override
		{
			shutdown();
			m_bClose = false;

			IF_F(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0);
			m_bSdlInit = true;

#if defined(OKAI_IMGUI_RENDERER_OPENGLES)
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
			m_glslVersion = "#version 300 es";
#else
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
			m_glslVersion = "#version 130";
#endif
			SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
			SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

			Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE;
			if (bFullScreen)
			{
				flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
			}

			m_pWin = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
			                          width, height, flags);
			if (!m_pWin)
			{
				shutdown();
				return false;
			}

			m_glCtx = SDL_GL_CreateContext(m_pWin);
			if (!m_glCtx)
			{
				shutdown();
				return false;
			}

			SDL_GL_MakeCurrent(m_pWin, m_glCtx);
			SDL_GL_SetSwapInterval(1);

#if defined(OKAI_IMGUI_RENDERER_OPENGL)
			glewExperimental = GL_TRUE;
			if (glewInit() != GLEW_OK)
			{
				shutdown();
				return false;
			}
			glGetError();
#endif

			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			m_bImGuiContext = true;
			ImGui::StyleColorsDark();

			if (!ImGui_ImplSDL2_InitForOpenGL(m_pWin, m_glCtx))
			{
				shutdown();
				return false;
			}
			m_bPlatformInit = true;

			if (!ImGui_ImplOpenGL3_Init(m_glslVersion.c_str()))
			{
				shutdown();
				return false;
			}
			m_bRendererInit = true;

			return true;
		}

		virtual void shutdown(void) override
		{
			if (m_bRendererInit)
			{
				ImGui_ImplOpenGL3_Shutdown();
				m_bRendererInit = false;
			}

			if (m_bPlatformInit)
			{
				ImGui_ImplSDL2_Shutdown();
				m_bPlatformInit = false;
			}

			if (m_bImGuiContext && ImGui::GetCurrentContext())
			{
				ImGui::DestroyContext();
				m_bImGuiContext = false;
			}

			if (m_glCtx)
			{
				SDL_GL_DeleteContext(m_glCtx);
				m_glCtx = nullptr;
			}

			if (m_pWin)
			{
				SDL_DestroyWindow(m_pWin);
				m_pWin = nullptr;
			}

			if (m_bSdlInit)
			{
				SDL_Quit();
				m_bSdlInit = false;
			}
		}

		virtual bool bClose(void) const override
		{
			return m_bClose || !m_pWin;
		}

		virtual void beginFrame(void) override
		{
			if (!m_pWin)
			{
				return;
			}

			SDL_Event event;
			while (SDL_PollEvent(&event))
			{
				ImGui_ImplSDL2_ProcessEvent(&event);
				if (event.type == SDL_QUIT)
				{
					m_bClose = true;
				}
				if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE)
				{
					m_bClose = true;
				}
			}

			ImGui_ImplOpenGL3_NewFrame();
			ImGui_ImplSDL2_NewFrame();
			ImGui::NewFrame();
		}

		virtual void endFrame(const float clearCol[4]) override
		{
			if (!m_pWin)
			{
				return;
			}

			ImGui::Render();

			int width = 0;
			int height = 0;
			SDL_GL_GetDrawableSize(m_pWin, &width, &height);
			glViewport(0, 0, width, height);
			glClearColor(clearCol[0], clearCol[1], clearCol[2], clearCol[3]);
			glClear(GL_COLOR_BUFFER_BIT);
			ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
			SDL_GL_SwapWindow(m_pWin);
		}

		virtual void getFramebufferSize(int *pW, int *pH) const override
		{
			if (!m_pWin)
			{
				return;
			}

			SDL_GL_GetDrawableSize(m_pWin, pW, pH);
		}

	private:
		SDL_Window *m_pWin = nullptr;
		SDL_GLContext m_glCtx = nullptr;
		std::string m_glslVersion;
		bool m_bClose = false;
		bool m_bSdlInit = false;
		bool m_bImGuiContext = false;
		bool m_bPlatformInit = false;
		bool m_bRendererInit = false;
	};

	ImGuiBackend *createImGuiBackend(void)
	{
		return new ImGuiBackendSDL();
	}

	const char *getImGuiBackendName(void)
	{
#if defined(OKAI_IMGUI_RENDERER_OPENGLES)
		return "SDL2 + OpenGL ES";
#else
		return "SDL2 + OpenGL";
#endif
	}
}

#else
namespace kai
{
	class ImGuiBackendNull : public ImGuiBackend
	{
	public:
		virtual bool init(const std::string &, int, int, bool) override
		{
			return false;
		}

		virtual void shutdown(void) override
		{
		}

		virtual bool bClose(void) const override
		{
			return true;
		}

		virtual void beginFrame(void) override
		{
		}

		virtual void endFrame(const float[4]) override
		{
		}

		virtual void getFramebufferSize(int *, int *) const override
		{
		}
	};

	ImGuiBackend *createImGuiBackend(void)
	{
		return new ImGuiBackendNull();
	}

	const char *getImGuiBackendName(void)
	{
		return "none";
	}
}
#endif
