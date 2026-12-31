// w_HiKThermal.cpp
// Created on: Feb 15, 2025
// Author: yankai

#include "w_HiKThermal.h"

namespace kai
{

	w_HiKThermal::w_HiKThermal()
	{
	}

	w_HiKThermal::~w_HiKThermal()
	{
		close();
	}

	bool w_HiKThermal::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "streamType", m_streamType);
		jKv(config, "vendorID", m_vendorID);
		jKv(config, "productID", m_productID);
		jKv(config, "sn", m_sn);

		return true;
	}

	bool w_HiKThermal::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &config = *m_pJ;
		config["streamType"] = m_streamType;
		config["vendorID"] = m_vendorID;
		config["productID"] = m_productID;
		config["sn"] = m_sn;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_HiKThermal::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_HiKThermal::open(void)
	{
		IF_F(!check());
		OPENKAI_RETURN_IF(m_bOpened, true);

		IF_F(!uvcOpen());

		IF_F(!getProtocolVersion());
		IF_F(!getDeviceInfo());

		if (!setStreamType(m_streamType))
		{
			LOG_I("setStreamType " + i2str(m_streamType) + " failed");
			return false;
		}

		IF_F(!uvcSetVideoMode());
		IF_F(!uvcStreamStart());

		m_bOpened = true;
		return true;
	}

	void w_HiKThermal::close(void)
	{
		this->w_RGBBase::close();

		uvcStreamClose();
		uvcClose();
	}

	int w_HiKThermal::usbGetLen(unsigned short wValue)
	{
		int result;
		unsigned char pData[2];
		const int len = 2;

		result = usbCtrlTransfer(kReqTypeGet, kReqGetLen, wValue, 0x0a00, pData, len, 0);
		OPENKAI_RETURN_IF(result == len, *(reinterpret_cast<unsigned short *>(pData)));

		return -1;
	}

	int w_HiKThermal::usbGetCur(unsigned short wValue, unsigned char *pData, unsigned short len)
	{
		// int r, c = 0;
		int result;

		result = usbCtrlTransfer(kReqTypeGet, kReqGetCur, wValue, 0x0a00, pData, len, 0);
		OPENKAI_RETURN_IF(result == len, len);

		return -1;
	}

	int w_HiKThermal::usbGetErrno(void)
	{
		int len;
		unsigned char pData[4];

		len = usbGetLen(kXUCSIDErrorCode);
		if (len < 0)
		{
			return -1;
		}
		if (usbGetCur(kXUCSIDErrorCode, pData, 1) < 0)
		{
			return -1;
		}

		printf("errno = %d\n", pData[0]);
		return static_cast<int>(pData[0]);
	}

	int w_HiKThermal::usbSetCur(unsigned short wValue, unsigned char *pData, unsigned short len)
	{
		// int r, c = 0;
		int result;

		result = usbCtrlTransfer(kReqTypeSet, kReqSetCur, wValue, 0x0a00, pData, len, 0);
		OPENKAI_RETURN_IF(result == len, len);

		return -1;
	}

	bool w_HiKThermal::usbSetCurFunc(unsigned short csID, unsigned char subID)
	{
		int len;

		len = usbGetLen(kXUCSIDCommandSwitch);
		IF_F(len != 2);

		unsigned char pFunc[2];
		pFunc[0] = (csID >> 8) & 0xff;
		pFunc[1] = subID;

		IF_F(usbSetCur(kXUCSIDCommandSwitch, pFunc, 2) < 0);

		return true;
	}

	int w_HiKThermal::usbSetCurData(unsigned short csID, unsigned char *pB)
	{
		int len;

		len = usbGetLen(csID);
		OPENKAI_RETURN_IF(len < 0, -1);

		OPENKAI_RETURN_IF(usbSetCur(csID, pB, len) < 0, -1);

		return len;
	}

	int w_HiKThermal::usbGetCurData(unsigned short csID, unsigned char *pB)
	{
		int len;

		len = usbGetLen(csID);
		OPENKAI_RETURN_IF(len < 0, -1);

		OPENKAI_RETURN_IF(usbGetCur(csID, pB, len) < 0, -1);

		return len;
	}

	int w_HiKThermal::usbCtrlTransfer(unsigned char bmRequestType, unsigned char bRequest,
	                                  unsigned short wValue, unsigned short wIndex,
	                                  unsigned char *data, uint16_t wLength, unsigned int timeout)
	{
		return libusb_control_transfer(uvc_get_libusb_handle(m_pHandleDev), bmRequestType, bRequest,
		                               wValue, wIndex,
		                               data, wLength, timeout);
	}

	bool w_HiKThermal::getProtocolVersion(void)
	{
		int len;
		unsigned char pData[4];

		len = usbGetLen(kXUCSIDProtocolVer);
		IF_F(len < 0);

		IF_F(usbGetCur(kXUCSIDProtocolVer, pData, len) < 0);
		printf("\n--- proto version: %s ---\n\n", pData);

		return true;
	}

	bool w_HiKThermal::setStreamType(unsigned char type)
	{
		unsigned char pData[1600] = {0};

		IF_F(!usbSetCurFunc(kXUCSIDThermal, kThermalStreamParam));

		IF_F(usbGetCurData(kXUCSIDThermal, pData) < 0);

		printf("0: chnlid = %d, stream_type = %d\n", pData[0], pData[1]);

		OPENKAI_RETURN_IF(pData[1] == type, true);

		pData[1] = type;
		IF_F(usbSetCurData(kXUCSIDThermal, pData) < 0);

		usbGetCurData(kXUCSIDThermal, pData);
		printf("1: chnlid = %d, stream_type = %d\n", pData[0], pData[1]);

		OPENKAI_RETURN_IF(pData[1] == type, true);
		return false;
	}

	bool w_HiKThermal::getDeviceInfo(void)
	{
		unsigned char pB[1600];

		printf("\n--- starting getDeviceInfo ----\n");
		IF_F(!usbSetCurFunc(kXUCSIDSystem, kSystemDeviceInfo));
		IF_F(usbGetCurData(kXUCSIDSystem, pB) < 0);

		uint8_t *ptr = pB;
		printf("\nfirmwareVersion: %s\n", ptr);
		ptr += 64;
		printf("encoderVersion: %s\n", ptr);
		ptr += 64;
		printf("hardwareVersion: %s\n", ptr);
		ptr += 64;
		printf("deviceName: %s\n", ptr);
		ptr += 64;
		printf("protocolVersion: %s\n", ptr);
		ptr += 4;
		printf("serialNumber: %s\n\n", ptr);

		char *pFW = reinterpret_cast<char *>(pB);
		pFW = strstr(pFW, "BUILD");
		pFW += 6;
		const unsigned int fwVer = static_cast<unsigned int>(strtol(pFW, nullptr, 10));
		printf("FW ver = %u\n", fwVer);

		return true;
	}

	bool w_HiKThermal::uvcOpen(void)
	{
		uvc_error_t result;

		result = uvc_init(&m_pCtx, nullptr);
		if (result < 0)
		{
			uvc_perror(result, "uvc_init");
			return false;
		}

		LOG_I("initialized");

		result = uvc_find_device(
		    m_pCtx,
		    &m_pDev,
		    m_vendorID,
		    m_productID,
		    (m_sn.empty()) ? nullptr
		                   : m_sn.c_str()); // filter devices: vendor_id, product_id, "serial_num"
		if (result < 0)
		{
			uvc_perror(result, "uvc_find_device");
			return false;
		}

		LOG_I("device found");

		result = uvc_open(m_pDev, &m_pHandleDev);
		if (result < 0)
		{
			uvc_perror(result, "uvc_open");
			return false;
		}

		LOG_I("device opened");

		uvc_print_diag(m_pHandleDev, stderr);

		return true;
	}

	void w_HiKThermal::uvcClose(void)
	{
		if (m_pHandleDev)
		{
			uvc_close(m_pHandleDev);
			m_pHandleDev = nullptr;
		}

		if (m_pDev)
		{
			uvc_unref_device(m_pDev);
			m_pDev = nullptr;
		}

		if (m_pCtx)
		{
			uvc_exit(m_pCtx);
			m_pCtx = nullptr;
		}
	}

	bool w_HiKThermal::uvcSetVideoMode(void)
	{
		int height = 0;

		const uvc_format_desc_t *fmtDesc = uvc_get_format_descs(m_pHandleDev);
		const uvc_frame_desc_t *frameDesc = fmtDesc->frame_descs;

		m_vSizeRGB.x() = frameDesc->wWidth;
		m_uvcFPS = 10000000 / frameDesc->dwDefaultFrameInterval;

		if (frameDesc->wWidth == 640)
		{
			m_vSizeRGB.y() = 512;
			height = 1033;
			m_uvcLen = 640 * 512 * 2;
		}
		else if (frameDesc->wWidth == 384)
		{
			m_vSizeRGB.y() = 288;
			height = 590;
			m_uvcLen = 384 * 288 * 2;
		}
		else if (frameDesc->wWidth == 256)
		{
			m_vSizeRGB.y() = 192;
			height = 400;
			m_uvcLen = 256 * 192 * 2;
		}

		m_uvcSize = 4640 + 2 * m_uvcLen;
		m_uvcOffset = m_uvcLen + 4640;

		LOG_I("width=" + i2str(m_vSizeRGB.x()) +
		      ", height=" + i2str(m_vSizeRGB.y()) +
		      ", size=" + i2str(m_uvcSize) +
		      ", len=" + i2str(m_uvcLen) +
		      ", offset=" + i2str(m_uvcOffset) +
		      ", FPS=" + i2str(m_uvcFPS));

		uvc_error result = uvc_get_stream_ctrl_format_size(
		    m_pHandleDev, &m_ctrl, UVC_FRAME_FORMAT_YUYV, // UVC_FRAME_FORMAT_UNKNOWN
		    m_vSizeRGB.x(), height, m_uvcFPS);

		IF_F(result != UVC_SUCCESS);

		return true;
	}

	bool w_HiKThermal::uvcStreamStart(void)
	{
		uvc_error_t result;

		result = uvc_stream_open_ctrl(m_pHandleDev, &m_pHandleStream, &m_ctrl);
		if (result != UVC_SUCCESS)
		{
			LOG_I("open_ctrl error!");
			uvc_perror(result, "open_ctrl");
			return false;
		}

		// r = uvc_stream_start(m_pHandleStream, sCbGetFrame, this, 0);
		result = uvc_stream_start(m_pHandleStream, nullptr, this, 0);
		if (result != UVC_SUCCESS)
		{
			LOG_I("stream_start error!");
			uvc_perror(result, "stream_start");
			uvcStreamClose();
			return false;
		}

		return true;
	}

	void w_HiKThermal::uvcStreamClose(void)
	{
		IF_(!m_pHandleStream);

		uvc_stream_close(m_pHandleStream);
		m_pHandleStream = nullptr;
	}

	void w_HiKThermal::cbGetFrame(uvc_frame *pMat)
	{
		NULL_(pMat);
	}

	void w_HiKThermal::update(void)
	{
		while (m_pT->bRun())
		{
			if (!m_bOpened)
			{
				if (!open())
				{
					close(); // keep it, as it may requires several tries to get connected
					m_pT->sleepT(kNsPerSec);
					continue;
				}
			}

			m_pT->autoFPS();

			uvc_frame_t *pFrame = nullptr;
			uvc_error_t result;

			// Get pFrame (blocking call)
			result = uvc_stream_get_frame(m_pHandleStream, &pFrame, kUsPerSec); // Timeout: 1 second
			if (result < 0 || !pFrame)
			{
				LOG_I("uvc_stream_get_frame: " + string(uvc_strerror(result)));
				continue;
			}

			if (pFrame->data_bytes != static_cast<size_t>(m_uvcSize))
			{
				LOG_I("Frame size wrong, " + i2str(pFrame->data_bytes) + " : " + i2str(m_uvcSize));
				continue;
			}

			// Mat mRGB;
			//  Mat mYUV = cv::Mat(m_vSizeRGB.y(), m_vSizeRGB.x(), CV_8UC2,
			//     ((unsigned char *)pFrame->data) + m_uvcOffset, Mat::AUTO_STEP);
			//  cv::cvtColor(mYUV, mRGB, COLOR_YUV2RGB_YUY2);
			//  int nHead = ((uint8_t *)pFrame->data)[4];

			Mat mRaw =
			    cv::Mat(m_vSizeRGB.y(), m_vSizeRGB.x(), CV_16UC1,
			            reinterpret_cast<uint16_t *>(static_cast<uint8_t *>(pFrame->data) + 4640),
			            Mat::AUTO_STEP);

			constexpr float kTemperatureScale = (1.0 / 64.0);
			Mat mC;
			mRaw.convertTo(mC, CV_32FC1, kTemperatureScale, -50.0);

			if (m_pRGBout)
			{
				m_pRGBout->set(mC);
			}
		}
	}

}
