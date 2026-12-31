/*
 * _HistEqualize.h
 *
 *  Created on: March 12, 2019
 *      Author: yankai
 */

#ifndef OpenKAI_src_Vision__HistEqualize_H_
#define OpenKAI_src_Vision__HistEqualize_H_

#include "../w_RGBBase.h"

namespace kai
{

	class _HistEqualize : public w_RGBBase
	{
	public:
		_HistEqualize();
		virtual ~_HistEqualize();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);

	private:
		void filter(void);
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((_HistEqualize *)This)->update();
			return NULL;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
	};

}
#endif
