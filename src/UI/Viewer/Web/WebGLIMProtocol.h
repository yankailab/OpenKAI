#ifndef OPENKAI_UI_VIEWER_WEB_WEB_GLIM_PROTOCOL_H
#define OPENKAI_UI_VIEWER_WEB_WEB_GLIM_PROTOCOL_H

#include "../../../Net/HttpServer.h"
#include "../../../DataObject/d_PCLMap.h"

#include <cstdint>
#include <memory>
#include <cstddef>
#include <string>
#include <vector>

namespace kai
{
	namespace webglim
	{
		// Dedicated accumulating-submap protocol, unrelated to geometry snapshots.
		constexpr uint32_t kMagic = 0x334d4c47; // LE bytes "GLM3"
		constexpr uint32_t kVersion = 3;
		constexpr uint32_t kHeaderBytes = 56;
		constexpr uint32_t kMaxChunkPoints = 65536;
		constexpr uint32_t kMaxSubmapPoints = 10000000;

		// Binary chunk header, all little-endian:
		// u32 magic,version,kind=1,headerBytes; u64 session,id,timestampNs;
		// u32 totalPoints,offsetPoints,countPoints,reserved=0; float32 xyz[].
		// Text data: reset(session,mapTimestampNs), submap(session,mapTimestampNs,id,
		// timestampNs,pointCount,pose), pose(session,mapTimestampNs,id,pose).
		// All u64 JSON fields are decimal strings; pose is column-major 4x4.
		// Client start/pause/next grants one outstanding data message. Every
		// text data message and binary chunk requires next; hello does not.
		class Stream
		{
		public:
			Stream(boost::asio::io_context &io, std::string hello, size_t maxClients = 8);
			~Stream();
			HttpServer::Upgrade upgradeHandler();
			// Retain the complete copied map for reconnects and slow clients.
			void publish(std::vector<d_PCLMap::Submap> submaps, uint64_t session,
			             uint64_t timestamp);
			size_t nClient() const;
			// Stop producer and HttpServer before calling stop().
			void stop();

		private:
			struct State;
			std::shared_ptr<State> m_state;
		};
	}
}
#endif
