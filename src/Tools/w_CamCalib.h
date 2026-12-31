#ifndef OPENKAI_TOOLS_W_CAM_CALIB_H
#define OPENKAI_TOOLS_W_CAM_CALIB_H

#include "../Base/w_ModuleBase.h"

#include <string>

namespace kai
{
	class w_CamCalib : public w_ModuleBase
	{
	public:
		w_CamCalib();
		~w_CamCalib() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;

		bool calibRGB(const char *pPath);
		Mat mC(void);
		Mat mD(void);

	protected:
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_CamCalib *>(pInstance))->update();
			return nullptr;
		}

	protected:
		string m_path = "";
		Vector2i m_vChessBoardSize = Vector2i::Zero(); // col, row
		float m_squareSize = 1.0;

		Mat m_mC;
		Mat m_mD;
	};

}
#endif
