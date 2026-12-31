/*
 * DataObjects.h
 *
 *  Created on: Nov 22, 2016
 *      Author: root
 */

#ifndef OpenKAI_src_Instance_DataStreams_H_
#define OpenKAI_src_Instance_DataStreams_H_

// Data streams
#include "../DataObject/d_BBoxStream.h"
#include "../DataObject/d_BytePacketStream.h"
#include "../DataObject/d_CANFrameStream.h"
#include "../DataObject/d_RadarObjStream.h"
#include "../DataObject/d_IMUStream.h"
#include "../DataObject/d_LineFrame.h"
#include "../DataObject/d_PCLFrame.h"
#include "../DataObject/d_PCLStream.h"
#include "../DataObject/d_PCLMap.h"
#include "../DataObject/d_SharedMemoryFrame.h"
#include "../DataObject/d_UGLIDCellStream.h"

#ifdef USE_MAVLINK
#include "../DataObject/d_MavlinkStream.h"
#endif

#ifdef USE_OPENCV
#include "../DataObject/d_RGBFrame.h"
#include "../DataObject/d_RGBDFrame.h"
#endif


#define ADD_DATA_STREAM(x)     \
	if (name == #x)             \
	{                           \
		return createInst<x>(); \
	}

namespace kai
{

	class DataObjects
	{
	public:
		DataObjects();
		virtual ~DataObjects();
		d_DataObjBase *createInstance(const string &name);

	private:
		template <typename T>
		d_DataObjBase *createInst(void);
	};

}

#endif
