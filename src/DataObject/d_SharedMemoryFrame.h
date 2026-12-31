// d_SharedMemoryFrame.h
// Created on: Sept 20, 2022
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_D_SHARED_MEMORY_FRAME_H
#define OPENKAI_DATA_OBJECT_D_SHARED_MEMORY_FRAME_H

#include "d_DataObjBase.h"

#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <cstdint>
#include <string>

namespace kai
{
	class d_SharedMemoryFrame : public d_DataObjBase
	{
	public:
		d_SharedMemoryFrame();
		virtual ~d_SharedMemoryFrame() override;

		virtual bool loadConfig(void) override;
		virtual bool saveConfig(bool bExport) override;

		bool open(void);
		void close(void);

		void set(uint8_t *pB, int nB, uint64_t tStamp = 0);
		uint64_t get(uint8_t *pB, int nB);

	protected:
		string m_shmName = "";
		int m_nB = 0;

		int m_fd = 0;
		void *m_pB = 0;

		bool m_bWriter = true;
		bool m_bOpened = false;
	};

}
#endif
