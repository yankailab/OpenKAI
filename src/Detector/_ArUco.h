/*
 * _ArUco.h
 *
 *  Created on: June 15, 2018
 *      Author: yankai
 */

#ifndef OpenKAI_src_Detector__ArUco_H_
#define OpenKAI_src_Detector__ArUco_H_

#include "../Detector/w_DetectorBase.h"

namespace kai
{

	class _ArUco : public w_DetectorBase
	{
	public:
		_ArUco();
		virtual ~_ArUco();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);
		virtual bool check(void);
		virtual void console(void *pConsole);

	private:
		void detect(void);
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((_ArUco *)This)->update();
			return NULL;
		}

	protected:
		cv::aruco::Dictionary m_dictionary;
		cv::aruco::ArucoDetector m_detector;
		uint8_t m_dict = aruco::DICT_4X4_50; // aruco::DICT_APRILTAG_16h5;
		float m_realSize = 0.05;

	};

}
#endif
