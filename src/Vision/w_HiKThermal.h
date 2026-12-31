// w_HiKThermal.h
// Created on: Feb 15, 2025
// Author: yankai

#ifndef OPENKAI_VISION_W_HI_K_THERMAL_H
#define OPENKAI_VISION_W_HI_K_THERMAL_H

#include "w_RGBBase.h"
#include "../Base/macro.h"

#include <libuvc/libuvc.h>
#include <libusb-1.0/libusb.h>
#include <cstdint>
#include <string>

// USB control requests.
// bmRequestType
constexpr int kReqTypeSet = 0x21;
constexpr int kReqTypeGet = 0xa1;

// bmRequest
constexpr int kReqSetCur = 0x01;
constexpr int kReqGetCur = 0x81;
constexpr int kReqGetLen = 0x85;

// wValue: CS ID
constexpr unsigned short kXUCSIDSystem = 0x0100;
// sub-function ID
constexpr unsigned char kSystemDeviceInfo = 0x01;
constexpr unsigned char kSystemReboot = 0x02;
constexpr unsigned char kSystemReset = 0x03;
constexpr unsigned char kSystemHardwareServer = 0x04;
constexpr unsigned char kSystemLocaltime = 0x05;
constexpr unsigned char kSystemUpdateFirmware = 0x06;
constexpr unsigned char kSystemDiagnosedData = 0x07;
constexpr unsigned char kSystemUpdateState = 0x08;

constexpr unsigned short kXUCSIDImage = 0x0200;
constexpr unsigned char kImageBrightness = 0x01;
constexpr unsigned char kImageContrast = 0x02;
constexpr unsigned char kImageBackgroundCorrect = 0x03;
constexpr unsigned char kImageManualCorrect = 0x04;
constexpr unsigned char kImageEnhancement = 0x05;
constexpr unsigned char kImageVideoAdjust = 0x06;

constexpr unsigned short kXUCSIDThermal = 0x0300;
constexpr unsigned char kThermalBasicParam = 0x01;
constexpr unsigned char kThermalMode = 0x02;
constexpr int kThermalModeNormal = 1;
constexpr int kThermalModeExpert = 2;

constexpr unsigned char kThermalAlgVersion = 0x04;
constexpr unsigned char kThermalStreamParam = 0x05;
constexpr int kStreamTypeYUVOnly = 6;
constexpr int kStreamTypeYUVRaw = 9;
constexpr int kStreamTypeYUVTEMP = 8;

constexpr unsigned char kThermalCalibrationFile = 0x0e;
constexpr unsigned char kThermalExpertRegions = 0x0f;
constexpr unsigned char kThermalExpertCorrectionParam = 0x10;
constexpr unsigned char kThermalExpertCorrectionStart = 0x11;
constexpr unsigned char kThermalTEMPRiseCalibration = 0x12;

constexpr unsigned short kXUCSIDProtocolVer = 0x0400;
constexpr unsigned short kXUCSIDCommandSwitch = 0x0500;
constexpr unsigned short kXUCSIDErrorCode = 0x0600;

constexpr char kUVCFmtAny[] = "any";
constexpr char kUVCFmtUncompressed[] = "uncompressed";
constexpr char kUVCFmtCompressed[] = "compressed";
constexpr char kUVCFmtYuyv[] = "yuyv";
constexpr char kUVCFmtUyvy[] = "uyvy";
constexpr char kUVCFmtRGB[] = "rgb";
constexpr char kUVCFmtBGR[] = "bgr";
constexpr char kUVCFmtMJPEG[] = "mjpeg";
constexpr char kUVCFmtGray8[] = "gray8";

namespace kai
{

	class w_HiKThermal : public w_RGBBase
	{
	public:
		w_HiKThermal();
		virtual ~w_HiKThermal() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;

		bool open(void) override;
		void close(void) override;

		static void sCbGetFrame(uvc_frame *pFrame, void *pInstance)
		{
			NULL_(pFrame);
			NULL_(pInstance);

			(static_cast<w_HiKThermal *>(pInstance))->cbGetFrame(pFrame);
		};

	private:
		int usbGetLen(unsigned short wValue);
		int usbGetCur(unsigned short wValue, unsigned char *pData, unsigned short len);
		int usbGetErrno(void);
		int usbSetCur(unsigned short wValue, unsigned char *pData, unsigned short len);
		bool usbSetCurFunc(unsigned short csID, unsigned char subID);
		int usbSetCurData(unsigned short csID, unsigned char *pB);
		int usbGetCurData(unsigned short csID, unsigned char *pB);
		int usbCtrlTransfer(unsigned char bmRequestType, unsigned char bRequest,
		                    unsigned short wValue, unsigned short wIndex,
		                    unsigned char *pData, uint16_t wLength, unsigned int timeout);

		bool getProtocolVersion(void);
		bool setStreamType(unsigned char type);
		bool getDeviceInfo(void);

		bool uvcOpen(void);
		void uvcClose(void);
		bool uvcSetVideoMode(void);
		bool uvcStreamStart(void);
		void uvcStreamClose(void);
		void cbGetFrame(uvc_frame *pMat);

		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_HiKThermal *>(pInstance))->update();
			return nullptr;
		}

	protected:
		uvc_context_t *m_pCtx = nullptr;
		uvc_device_t *m_pDev = nullptr;
		uvc_device_handle_t *m_pHandleDev = nullptr;
		uvc_stream_ctrl_t m_ctrl;
		uvc_stream_handle_t *m_pHandleStream = nullptr;
		uvc_frame_callback_t *m_pCB = nullptr; // (uvc_frame_t* frame, void* ptr)

		int m_uvcFPS;
		int m_uvcSize;
		int m_uvcOffset;
		int m_uvcLen;

		int m_streamType = 2;
		int m_vendorID = 0;
		int m_productID = 0;
		string m_sn = "";

		// add 99-hik.rules to /etc/udev/rules.d/
		// sudo nano /etc/udev/rules.d/99-hik.rules
		// SUBSYSTEM=="usb", ATTRS{idVendor}=="2bdf", MODE:="0666"
	};
}
#endif
