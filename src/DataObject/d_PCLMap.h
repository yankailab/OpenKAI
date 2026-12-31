#ifndef OPENKAI_DATA_OBJECT_D_PCL_MAP_H
#define OPENKAI_DATA_OBJECT_D_PCL_MAP_H

#include "d_DataObjBase.h"

#include <cstdint>
#include <shared_mutex>
#include <vector>

namespace kai
{
	class d_PCLMap : public d_DataObjBase
	{
	public:
		struct Submap
		{
			uint64_t m_id = 0;
			uint64_t m_tStamp = 0;
			Isometry3d m_pose = Isometry3d::Identity();
			vector<Vector3f> m_points;
		};

		d_PCLMap();
		void set(const vector<Submap> &src, uint64_t session, uint64_t tStamp = 0);
		uint64_t get(vector<Submap> &dest, uint64_t &session);

	private:
		vector<Submap> m_vSubmaps;
		uint64_t m_session = 0;
		std::shared_mutex m_sMutex;
	};
}
#endif
