/*
 * _SingleTracker.h
 *
 *  Created on: Aug 21, 2015
 *      Author: yankai
 */

#ifndef OpenKAI_src_Tracker__SingleTracker_H_
#define OpenKAI_src_Tracker__SingleTracker_H_

#include "../DataObject/d_RGBFrame.h"
#include "w_TrackerBase.h"

namespace kai
{

	class _SingleTracker : public w_TrackerBase
	{
	public:
		_SingleTracker();
		virtual ~_SingleTracker();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);

		void createTracker(void);

	protected:
		void track(void);
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((_SingleTracker *)This)->update();
			return NULL;
		}

	protected:
		Ptr<Tracker> m_pTracker;
	};

}
#endif
