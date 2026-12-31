// w_TrackerBase.h
// Created on: Aug 28, 2018
// Author: yankai

#ifndef OPENKAI_TRACKER_W_TRACKER_BASE_H
#define OPENKAI_TRACKER_W_TRACKER_BASE_H

#include <opencv2/tracking.hpp>

#include "../Base/w_ModuleBase.h"
#include "../Utility/utilCV.h"
#include "../DataObject/d_RGBFrame.h"
#include "../DataObject/d_BBoxStream.h"

#include <cstdint>
#include <mutex>
#include <string>

namespace kai
{

	enum TRACK_STATE
	{
		track_init,
		track_update,
		track_stop
	};

	class w_TrackerBase : public w_ModuleBase
	{
	public:
		w_TrackerBase();
		virtual ~w_TrackerBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual void update(void) override;
		virtual bool check(void) override;
		virtual void draw(void *pMat);
		virtual void console(void *pConsole) override;

		virtual void createTracker(void);
		virtual bool startTrack(const Vector4f &bb);
		virtual void stopTrack(void);

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		d_BBoxStream *m_pBBout = nullptr;
		std::mutex m_mutex;
		uint64_t m_tFrame = 0;
		uint64_t m_tPublished = 0;
		Rect m_rBB;
		Vector4f m_bb = Vector4f::Zero();
		float m_margin = 0.0;

		Rect m_newBB;
		uint64_t m_iSet = 0;
		uint64_t m_iInit = 0;

		string m_trackerType = "";
		TRACK_STATE m_trackState = track_stop;
	};

}
#endif
