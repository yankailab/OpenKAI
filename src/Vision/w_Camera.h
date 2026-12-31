/*
 * w_Camera.h
 *
 *  Created on: Aug 22, 2015
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_W_CAMERA_H
#define OPENKAI_VISION_W_CAMERA_H

#include "w_RGBBase.h"

namespace kai
{

	class w_Camera : public w_RGBBase
	{
	public:
		w_Camera();
		virtual ~w_Camera() override;

		virtual bool loadConfig(void) override;
		virtual bool saveConfig(bool bExport) override;
		virtual bool start(void) override;

		bool open(void) override;
		void close(void) override;

	private:
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Camera *>(pInstance))->update();
			return nullptr;
		}

	protected:
		int m_deviceID = 0;
		VideoCapture m_camera;
	};

}
#endif
