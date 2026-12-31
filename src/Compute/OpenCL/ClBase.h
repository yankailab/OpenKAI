#ifndef OPENKAI_COMPUTE_OPEN_CL_CL_BASE_H
#define OPENKAI_COMPUTE_OPEN_CL_CL_BASE_H

#include "../../Base/Base.h"

#define CL_TARGET_OPENCL_VERSION 300
#include <CL/cl.h>
#include <string>

constexpr int kClSourceBytes = 102400;

namespace kai
{

	class ClBase : public Base
	{
	public:
		ClBase();
		virtual ~ClBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool check(void);

	protected:
		virtual void getPlatformInfo(void);

		virtual bool setupCL(void);
		virtual bool setupKernel(void);

	protected:
		int m_iTargetPlatformIdx = 0;
		int m_iTargetDevIdx = 0;

		string m_targetPlatformName = "";
		string m_targetDevName = "";

		cl_device_id m_clDev;

		cl_context m_clContext;
		cl_context_properties *m_pCLContextProps = nullptr;
		cl_queue_properties *m_pCLQProp = nullptr;

		cl_command_queue m_clCmdQ;

		string m_fKernel = "";
		string m_buildOpt = "";
		string m_kName;
		cl_program m_clProgram;
		cl_kernel m_clKernel;
	};

}
#endif
