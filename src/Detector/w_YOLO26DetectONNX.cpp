// w_YOLO26DetectONNX.cpp
// Created on: Jun 3, 2026
// Author: yankai
#include "w_YOLO26DetectONNX.h"

namespace kai
{

	static bool clipBox(const Mat &input, BBOX_OBJ &bb)
	{
		float left = std::max(0.0f, bb.m_vPos.x());
		float top = std::max(0.0f, bb.m_vPos.y());
		const float right = std::min(static_cast<float>(input.cols),
			bb.m_vPos.x() + bb.m_vDim.x());
		const float bottom = std::min(static_cast<float>(input.rows),
			bb.m_vPos.y() + bb.m_vDim.y());
		if (right <= left || bottom <= top)
		{
			return true;
		}

		bb.setPos(Vector3f(left, top, 0));
		bb.setDim(Vector3f(right - left, bottom - top, 0));
		return false;
	}

	w_YOLO26DetectONNX::w_YOLO26DetectONNX()
	    : m_env(ORT_LOGGING_LEVEL_WARNING, "OpenKAI_w_YOLO26DetectONNX"),
	      m_memoryInfo(Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault))
	{
		m_vModelInputSize = Vector2i(640, 640);
		m_vClass = vector<string>{"person", "bicycle", "car",
		                          "motorcycle", "airplane", "bus",
		                          "train", "truck", "boat",
		                          "traffic light", "fire hydrant", "stop sign",
		                          "parking meter", "bench", "bird",
		                          "cat", "dog", "horse",
		                          "sheep", "cow", "elephant",
		                          "bear", "zebra", "giraffe",
		                          "backpack", "umbrella", "handbag",
		                          "tie", "suitcase", "frisbee",
		                          "skis", "snowboard", "sports ball",
		                          "kite", "baseball bat", "baseball glove",
		                          "skateboard", "surfboard", "tennis racket",
		                          "bottle", "wine glass", "cup",
		                          "fork", "knife", "spoon",
		                          "bowl", "banana", "apple",
		                          "sandwich", "orange", "broccoli",
		                          "carrot", "hot dog", "pizza",
		                          "donut", "cake", "chair",
		                          "couch", "potted plant", "bed",
		                          "dining table", "toilet", "tv",
		                          "laptop", "mouse", "remote",
		                          "keyboard", "cell phone", "microwave",
		                          "oven", "toaster", "sink",
		                          "refrigerator", "book", "clock",
		                          "vase", "scissors", "teddy bear",
		                          "hair drier", "toothbrush"};
	}

	w_YOLO26DetectONNX::~w_YOLO26DetectONNX()
	{
		DEL(m_pSession);
	}

	bool w_YOLO26DetectONNX::loadConfig(void)
	{
		IF_F(!this->w_DetectorBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "confidence", m_confidence);
		jKv(config, "score", m_score);
		jKv(config, "nms", m_nms);
		jKv(config, "bLetterBoxForSquare", m_bLetterBoxForSquare);
		jKv<int>(config, "vModelInputSize", m_vModelInputSize);
		jKv(config, "bSwapRB", m_bSwapRB);
		jKv(config, "scale", m_scale);
		jKv(config, "nThread", m_nThread);

		IF_F(!loadModel());

		return true;
	}

	bool w_YOLO26DetectONNX::saveConfig(bool bExport)
	{
		IF_F(!w_DetectorBase::saveConfig(false));

		json &config = *m_pJ;
		config["confidence"] = m_confidence;
		config["score"] = m_score;
		config["nms"] = m_nms;
		config["bLetterBoxForSquare"] = m_bLetterBoxForSquare;
		config["vModelInputSize"] = {m_vModelInputSize.x(), m_vModelInputSize.y()};
		config["bSwapRB"] = m_bSwapRB;
		config["scale"] = m_scale;
		config["nThread"] = m_nThread;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_YOLO26DetectONNX::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_YOLO26DetectONNX::check(void)
	{
		NULL_F(m_pSession);

		return this->w_DetectorBase::check();
	}

	void w_YOLO26DetectONNX::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_DetectorBase::console(pConsole);
		IF_(!check());
	}

	bool w_YOLO26DetectONNX::loadModel(void)
	{
		DEL(m_pSession);

		try
		{
			m_sessionOptions.SetIntraOpNumThreads(m_nThread);
			m_sessionOptions.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_EXTENDED);
			m_pSession = new Ort::Session(m_env, m_fModel.c_str(), m_sessionOptions);

			Ort::AllocatorWithDefaultOptions allocator;
			Ort::AllocatedStringPtr inputName = m_pSession->GetInputNameAllocated(0, allocator);
			Ort::AllocatedStringPtr outputName = m_pSession->GetOutputNameAllocated(0, allocator);
			m_inputName = inputName.get();
			m_outputName = outputName.get();
		}
		catch (const Ort::Exception &cause)
		{
			LOG_E("ONNX Runtime load failed: " + string(cause.what()));
			return false;
		}

		return true;
	}

	Mat w_YOLO26DetectONNX::formatToSquare(const Mat &mSrc)
	{
		int col = mSrc.cols;
		int row = mSrc.rows;
		int maxSide = MAX(col, row);
		cv::Mat mResult = Mat::zeros(maxSide, maxSide, CV_8UC3);
		mSrc.copyTo(mResult(Rect(0, 0, col, row)));
		return mResult;
	}

	void w_YOLO26DetectONNX::detect(void)
	{
		IF_(!check());

		Mat input;
		const uint64_t tStamp = m_pRGBin->get(input);
		IF_(tStamp == m_tLastInput);
		m_tLastInput = tStamp;
		IF_(input.empty());
		m_pBBout->setContainerDim(Vector3f(input.cols, input.rows, 0));
		const Mat mIn = m_bLetterBoxForSquare && m_vModelInputSize.x() == m_vModelInputSize.y()
		                    ? formatToSquare(input) : input;

		Mat mResized;
		cv::resize(mIn, mResized, cv::Size(m_vModelInputSize.x(), m_vModelInputSize.y()));

		vector<float> vTensor;
		matToTensor(mResized, &vTensor);

		vector<int64_t> vInputShape = {1, 3, m_vModelInputSize.y(), m_vModelInputSize.x()};
		Ort::Value inputTensor = Ort::Value::CreateTensor<float>(
		    m_memoryInfo,
		    vTensor.data(),
		    vTensor.size(),
		    vInputShape.data(),
		    vInputShape.size());

		const char *pInputName[] = {m_inputName.c_str()};
		const char *pOutputName[] = {m_outputName.c_str()};
		vector<BBOX_OBJ> vBB;

		try
		{
			vector<Ort::Value> vOutput = m_pSession->Run(
			    Ort::RunOptions{nullptr}, pInputName, &inputTensor, 1, pOutputName, 1);

			float *pData = vOutput[0].GetTensorMutableData<float>();
			vector<int64_t> vShape = vOutput[0].GetTensorTypeAndShapeInfo().GetShape();

			if (!parseEnd2End(pData, vShape, mIn, vBB))
			{
				parseOneToMany(pData, vShape, mIn, vBB);
			}
		}
		catch (const Ort::Exception &cause)
		{
			LOG_E("ONNX Runtime inference failed: " + string(cause.what()));
			return;
		}

		// Letterboxing pads the bottom/right; publish only boxes within the source image.
		vBB.erase(std::remove_if(vBB.begin(), vBB.end(),
		                         [&input](BBOX_OBJ &bb)
		                         {
			                         return clipBox(input, bb);
		                         }), vBB.end());

		m_pBBout->add(vBB, tStamp);
	}

	void w_YOLO26DetectONNX::matToTensor(const Mat &mSrc, vector<float> *pvTensor)
	{
		NULL_(pvTensor);

		Mat mFloat;
		mSrc.convertTo(mFloat, CV_32FC3, m_scale);

		if (m_bSwapRB)
		{
			cv::cvtColor(mFloat, mFloat, cv::COLOR_BGR2RGB);
		}

		vector<Mat> vCHW;
		cv::split(mFloat, vCHW);

		pvTensor->resize(3 * m_vModelInputSize.x() * m_vModelInputSize.y());
		const size_t nChannel = m_vModelInputSize.x() * m_vModelInputSize.y();
		for (int i = 0; i < 3; i++)
		{
			memcpy(pvTensor->data() + i * nChannel, vCHW[i].data, nChannel * sizeof(float));
		}
	}

	bool w_YOLO26DetectONNX::parseEnd2End(float *pData, const vector<int64_t> &vShape,
	                                      const Mat &mIn, vector<BBOX_OBJ> &vBB)
	{
		NULL_F(pData);
		IF_F(vShape.size() != 3);
		IF_F(vShape[2] < 6);
		IF_F(vShape[1] > 1000);

		const float kx = static_cast<float>(mIn.cols) / static_cast<float>(m_vModelInputSize.x());
		const float ky = static_cast<float>(mIn.rows) / static_cast<float>(m_vModelInputSize.y());

		for (int predictionIdx = 0; predictionIdx < vShape[1]; predictionIdx++)
		{
			float *pD = pData + predictionIdx * vShape[2];
			float confidence = pD[4];
			IF_CONT(confidence < m_confidence);

			const int iClass = static_cast<int>(pD[5] + 0.5);
			IF_CONT(iClass < 0 || iClass >= static_cast<int>(m_vClass.size()));

			int left = static_cast<int>(pD[0] * kx);
			int top = static_cast<int>(pD[1] * ky);
			int right = static_cast<int>(pD[2] * kx);
			int bottom = static_cast<int>(pD[3] * ky);

			left = std::max(0, std::min(left, mIn.cols - 1));
			top = std::max(0, std::min(top, mIn.rows - 1));
			right = std::max(0, std::min(right, mIn.cols - 1));
			bottom = std::max(0, std::min(bottom, mIn.rows - 1));
			IF_CONT(right <= left || bottom <= top);

			BBOX_OBJ bb;
			bb.setType(obj_bbox);
			bb.setPos(Vector3f(left, top, 0));
			bb.setDim(Vector3f(right - left, bottom - top, 0));
			bb.addClass(
			    iClass, m_vClass[iClass],
			    static_cast<int8_t>(std::max(0.0f, std::min(1.0f, confidence)) * 100.0f + 0.5f));

			vBB.push_back(bb);
			LOG_I("Class: " + i2str(bb.getTopClassID()));
		}

		return true;
	}

	bool w_YOLO26DetectONNX::parseOneToMany(float *pData, const vector<int64_t> &vShape,
	                                        const Mat &mIn, vector<BBOX_OBJ> &vBB)
	{
		NULL_F(pData);
		IF_F(vShape.size() != 3);

		int nPrediction;
		int nDimension;
		const bool bChannelFirst = vShape[1] < vShape[2];

		if (bChannelFirst)
		{
			nDimension = vShape[1];
			nPrediction = vShape[2];
		}
		else
		{
			nPrediction = vShape[1];
			nDimension = vShape[2];
		}

		IF_F(nDimension < 5);
		const int nClass = nDimension - 4;
		IF_F(nClass <= 0);

		const float kx = static_cast<float>(mIn.cols) / static_cast<float>(m_vModelInputSize.x());
		const float ky = static_cast<float>(mIn.rows) / static_cast<float>(m_vModelInputSize.y());

		vector<int> vClassID;
		vector<float> vConfidence;
		vector<cv::Rect> vBox;

		for (int predictionIdx = 0; predictionIdx < nPrediction; predictionIdx++)
		{
			const float centerX =
			    bChannelFirst ? pData[predictionIdx] : pData[predictionIdx * nDimension];
			const float centerY = bChannelFirst ? pData[nPrediction + predictionIdx]
			                              : pData[predictionIdx * nDimension + 1];
			const float boxWidth = bChannelFirst ? pData[2 * nPrediction + predictionIdx]
			                               : pData[predictionIdx * nDimension + 2];
			const float boxHeight = bChannelFirst ? pData[3 * nPrediction + predictionIdx]
			                                : pData[predictionIdx * nDimension + 3];

			int iClass = -1;
			float maxClassScore = 0.0;
			for (int j = 0; j < nClass; j++)
			{
				const float score = bChannelFirst ? pData[(j + 4) * nPrediction + predictionIdx]
				                            : pData[predictionIdx * nDimension + 4 + j];
				if (score > maxClassScore)
				{
					maxClassScore = score;
					iClass = j;
				}
			}

			if (maxClassScore > m_score && iClass >= 0 &&
			    iClass < static_cast<int>(m_vClass.size()))
			{
				const int left = static_cast<int>((centerX - 0.5 * boxWidth) * kx);
				const int top = static_cast<int>((centerY - 0.5 * boxHeight) * ky);
				const int width = static_cast<int>(boxWidth * kx);
				const int height = static_cast<int>(boxHeight * ky);

				vConfidence.push_back(maxClassScore);
				vClassID.push_back(iClass);
				vBox.push_back(cv::Rect(left, top, width, height));
			}
		}

		vector<int> nmsResult;
		cv::dnn::NMSBoxes(vBox, vConfidence, m_score, m_nms, nmsResult);

		for (unsigned long resultIdx = 0; resultIdx < nmsResult.size(); resultIdx++)
		{
			const int idx = nmsResult[resultIdx];

			const cv::Rect &rect = vBox[idx];
			BBOX_OBJ bb;
			bb.setType(obj_bbox);
			bb.setPos(Vector3f(rect.x, rect.y, 0));
			bb.setDim(Vector3f(rect.width, rect.height, 0));
			bb.addClass(vClassID[idx], m_vClass[vClassID[idx]],
			            static_cast<int8_t>(
			                std::max(0.0f, std::min(1.0f, vConfidence[idx])) * 100.0f + 0.5f));

			vBB.push_back(bb);
			LOG_I("Class: " + i2str(bb.getTopClassID()));
		}

		return true;
	}

	void w_YOLO26DetectONNX::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			detect();
		}
	}
}
