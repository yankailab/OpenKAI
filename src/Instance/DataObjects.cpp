/*
 * DataObjects.cpp
 *
 *  Created on: Nov 22, 2016
 *      Author: yankai
 */

#include "DataObjects.h"

namespace kai
{

	DataObjects::DataObjects()
	{
	}

	DataObjects::~DataObjects()
	{
	}

	d_DataObjBase *DataObjects::createInstance(const string &name)
	{
		IF_N(name.empty());

		ADD_DATA_STREAM(d_BBoxStream);
		ADD_DATA_STREAM(d_BytePacketStream);
		ADD_DATA_STREAM(d_CANFrameStream);
		ADD_DATA_STREAM(d_RadarObjStream);
		ADD_DATA_STREAM(d_IMUStream);
		ADD_DATA_STREAM(d_LineFrame);
#ifdef USE_MAVLINK
		ADD_DATA_STREAM(d_MavlinkStream);
#endif
		ADD_DATA_STREAM(d_PCLFrame);
		ADD_DATA_STREAM(d_PCLStream);
		ADD_DATA_STREAM(d_PCLMap);
		ADD_DATA_STREAM(d_SharedMemoryFrame);
		ADD_DATA_STREAM(d_UGLIDCellStream);
#ifdef USE_OPENCV
		ADD_DATA_STREAM(d_RGBFrame);
		ADD_DATA_STREAM(d_RGBDFrame);
#endif

		return nullptr;
	}

	template <typename T>
	d_DataObjBase *DataObjects::createInst(void)
	{
		T *pInst = new T();
		return pInst;
	}

}
