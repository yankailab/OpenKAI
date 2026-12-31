// w_NavBase.h
// Created on: May 29, 2018
// Author: yankai

#ifndef OPENKAI_NAVIGATION_W_NAV_BASE_H
#define OPENKAI_NAVIGATION_W_NAV_BASE_H

#include "../Universe/w_TransformRigid.h"

#include <mutex>
#include <cstdint>

namespace kai
{

	class w_NavBase : public w_ModuleBase
	{
	public:
		w_NavBase();
		virtual ~w_NavBase() override;

		virtual bool loadConfig(void) override;
		bool link(InstanceMgr *pM) override;
		bool saveConfig(bool bExport) override;
		virtual void console(void *pConsole) override;

		virtual float confidence(void);
		// Navigation confidence in percent; zero means unavailable or stale.
		virtual void setConfidence(float confidence);

		// TODO: add global positioning, etc.

	protected:
		w_TransformRigid *m_pTf = nullptr;
		float m_confidence = 0.0;
		uint64_t m_tConfidenceTimeoutNs = 0; // zero disables expiry
		uint64_t m_tConfidenceUpdatedNs = 0;
		std::mutex m_mtxConfidence;
	};

}
#endif
