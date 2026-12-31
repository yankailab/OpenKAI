/*
 * w_SingleTracker.h
 *
 *  Created on: Aug 21, 2015
 *      Author: yankai
 */

#ifndef OPENKAI_TRACKER_W_SINGLE_TRACKER_H
#define OPENKAI_TRACKER_W_SINGLE_TRACKER_H

#include "../DataObject/d_RGBFrame.h"
#include "w_TrackerBase.h"

namespace kai
{

	class w_SingleTracker : public w_TrackerBase
	{
	public:
		w_SingleTracker();
		virtual ~w_SingleTracker() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;

		void createTracker(void) override;

	protected:
		void track(void);
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_SingleTracker *>(pInstance))->update();
			return nullptr;
		}

	protected:
		Ptr<Tracker> m_pTracker;
	};

}
#endif
