// w_YOLO26DetectONNX.h
// Created on: Jun 3, 2026
// Author: yankai

#ifndef OPENKAI_DETECTOR_W_YOLO26_DETECT_ONNX_H
#define OPENKAI_DETECTOR_W_YOLO26_DETECT_ONNX_H

#include "w_DetectorBase.h"

#include <onnxruntime_cxx_api.h>
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <vector>

namespace kai
{

	class w_YOLO26DetectONNX : public w_DetectorBase
	{
	public:
		w_YOLO26DetectONNX();
		~w_YOLO26DetectONNX() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

		virtual bool loadModel(void) override;

	private:
		Mat formatToSquare(const Mat &mSrc);
		void detect(void);
		void matToTensor(const Mat &mSrc, vector<float> *pvTensor);
		bool parseEnd2End(float *pData, const vector<int64_t> &vShape, const Mat &mIn,
		                  vector<BBOX_OBJ> &vBB);
		bool parseOneToMany(float *pData, const vector<int64_t> &vShape, const Mat &mIn,
		                    vector<BBOX_OBJ> &vBB);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_YOLO26DetectONNX *>(pInstance))->update();
			return nullptr;
		}

	protected:
		Ort::Env m_env;
		Ort::SessionOptions m_sessionOptions;
		Ort::MemoryInfo m_memoryInfo;
		Ort::Session *m_pSession = nullptr;

		string m_inputName;
		string m_outputName;

		float m_confidence = 0.25;
		float m_score = 0.45;
		float m_nms = 0.5;
		bool m_bLetterBoxForSquare = true;
		Vector2i m_vModelInputSize = Vector2i::Zero();
		bool m_bSwapRB = true;
		float m_scale = 1.0 / 255.0;
		int m_nThread = 1;
	};

}
#endif
