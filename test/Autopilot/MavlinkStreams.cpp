#ifdef WITH_ARDUPILOT

#include "../../src/Autopilot/FC/ArduPilot/w_APMavBase.h"
#include "../../src/Autopilot/FC/ArduPilot/w_APMavRTCM.h"

#include <cassert>
#include <cmath>
#include <array>

namespace
{
	using namespace kai;
	using Messages = vector<mavlink_message_t>;

	class w_AutopilotHarness : public w_APMavBase
	{
	public:
		using w_APMavBase::updateApMavRecv;
		using w_APMavBase::updateApMavSend;

		void requestArm(void)
		{
			m_arm = apArm_arm;
		}
	};

	class w_RTCMHarness : public w_APMavRTCM
	{
	public:
		using w_APMavRTCM::writeMavlink;
	};

	struct RTCMAssembly
	{
		static void receive(void *message, void *context)
		{
			auto &self = *static_cast<RTCMAssembly *>(context);
			const auto &part = static_cast<MavGpsRTCMData *>(message)->get();
			assert(part.len <= sizeof(part.data));
			++self.m_callbacks;
			if (!(part.flags & 1))
			{
				assert(self.m_received == 0);
				self.m_bytes.insert(self.m_bytes.end(), part.data, part.data + part.len);
				return;
			}
			const unsigned fragment = (part.flags >> 1) & 3;
			if (self.m_received == 0)
			{
				self.m_sequence = part.flags >> 3;
			}
			assert(self.m_sequence == static_cast<unsigned>(part.flags >> 3));
			assert(!(self.m_received & (1U << fragment)));
			self.m_fragments[fragment].assign(part.data, part.data + part.len);
			self.m_received |= 1U << fragment;
			if (part.len < sizeof(part.data))
			{
				self.m_fragmentCount = fragment + 1;
			}
			else if (self.m_received == 15)
			{
				self.m_fragmentCount = 4;
			}
			if (self.m_fragmentCount && self.m_received == (1U << self.m_fragmentCount) - 1)
			{
				for (unsigned i = 0; i < self.m_fragmentCount; ++i)
				{
					self.m_bytes.insert(self.m_bytes.end(), self.m_fragments[i].begin(),
					                    self.m_fragments[i].end());
				}
				self.m_received = self.m_fragmentCount = 0;
			}
		}

		vector<uint8_t> m_bytes;
		std::array<vector<uint8_t>, 4> m_fragments;
		unsigned m_received = 0;
		unsigned m_fragmentCount = 0;
		unsigned m_sequence = 0;
		unsigned m_callbacks = 0;
	};

	void testAutopilotStreams(bool testEncoding)
	{
		JsonCfg cfg;
		cfg.setJson({
		    {"mavlink", {{"class", "d_MavlinkStream"}}},
		    {"transform", {{"class", "w_TransformRigid"}}},
		    {"autopilot", {{"class", "w_APMavBase"}, {"w_TransformRigid", "transform"},
		      {"d_MavlinkStreamIn", "mavlink"},
		      {"mavMsgInt", {{"attitude", {{"id", MAVLINK_MSG_ID_ATTITUDE}, {"tInt", 0.1}}}}}}},
		});
		InstanceMgr instances;
		json &config = *cfg.getJson();
		assert(instances.addDataObject("mavlink", &cfg, &config["mavlink"]));
		assert(instances.addModule("transform", &cfg, &config["transform"]));
		assert(instances.initAll());
		auto *transform = static_cast<w_TransformRigid *>(instances.findModule("transform"));
		w_AutopilotHarness autopilot;
		autopilot.setName("autopilot");
		autopilot.setConfig(&cfg, &config["autopilot"]);
		assert(autopilot.loadConfig());
		assert(autopilot.link(&instances));
		assert(autopilot.check());
		auto *pMavStreamin = static_cast<d_MavlinkStream *>(instances.findDataObject("mavlink"));
		assert(autopilot.getMavlinkStream() == pMavStreamin);
		assert(pMavStreamin->get<MavAttitude>()->getDesiredInterval() == kNsPerSec / 10);

		mavlink_message_t encoded{};
		mavlink_msg_heartbeat_pack(1, 2, &encoded, MAV_TYPE_QUADROTOR,
			MAV_AUTOPILOT_ARDUPILOTMEGA, 0, 7, MAV_STATE_ACTIVE);
		assert(pMavStreamin->decode(encoded));
		mavlink_attitude_t attitude{};
		attitude.roll = 0.25;
		attitude.pitch = -0.5;
		attitude.yaw = 1.0;
		mavlink_msg_attitude_encode(1, 2, &encoded, &attitude);
		assert(pMavStreamin->decode(encoded));
		autopilot.updateApMavRecv();
		assert(autopilot.getArm() == apArm_disarm);
		assert(autopilot.getCustomMode() == 7);
		assert(std::abs(transform->getAngles().x() - 0.25) < 1e-6);
		assert(std::abs(transform->getAngles().y() + 0.5) < 1e-6);
		assert(std::abs(transform->getAngles().z() - 1.0) < 1e-6);

		if (!testEncoding)
		{
			return;
		}

		autopilot.requestArm();
		autopilot.setCustomMode(7);
		autopilot.updateApMavSend();
		Messages queued;
		pMavStreamin->getEncodedMsgs(queued);
		bool armed = false;
		for (const auto &message : queued)
		{
			if (message.msgid != MAVLINK_MSG_ID_COMMAND_LONG)
			{
				continue;
			}
			encoded = message;
			mavlink_command_long_t command{};
			mavlink_msg_command_long_decode(&encoded, &command);
			if (command.command == MAV_CMD_COMPONENT_ARM_DISARM)
			{
				assert(command.param1 == 1);
				armed = true;
			}
		}
		assert(armed);
		assert(pMavStreamin->get<MavHeartbeat>()->get().custom_mode == 7);

		// One operation queues two PARAM_SET values; both must survive until encoding.
		const uint64_t cursor = pMavStreamin->getEncodedMsgs(queued);
		AP_MOUNT mount{};
		mount.init();
		mount.m_config.stab_pitch = 1;
		mount.m_config.stab_roll = 0;
		autopilot.setMount(mount);
		pMavStreamin->getEncodedMsgs(queued, cursor);
		assert(queued.size() == 4);
		bool tilt = false;
		bool roll = false;
		for (const auto &message : queued)
		{
			if (message.msgid != MAVLINK_MSG_ID_PARAM_SET)
			{
				continue;
			}
			mavlink_param_set_t parameter{};
			mavlink_msg_param_set_decode(&message, &parameter);
			if (string(parameter.param_id) == "MNT_STAB_TILT")
			{
				assert(parameter.param_value == 1);
				tilt = true;
			}
			if (string(parameter.param_id) == "MNT_STAB_ROLL")
			{
				assert(parameter.param_value == 0);
				roll = true;
			}
		}
		assert(tilt && roll);
	}

	void testRTCMStreams(bool testEncoding)
	{
		JsonCfg cfg;
		cfg.setJson({
		    {"mavlink", {{"class", "d_MavlinkStream"}}},
		    {"corrections", {{"class", "d_BytePacketStream"}}},
		    {"rtcm", {{"class", "w_APMavRTCM"},
		              {"d_BytePacketStreamIn", "corrections"},
		              {"d_MavlinkStreamOut", "mavlink"}}},
		});
		InstanceMgr instances;
		json &config = *cfg.getJson();
		for (const string name : {"mavlink", "corrections"})
		{
			assert(instances.addDataObject(name, &cfg, &config[name]));
		}
		assert(instances.initAll());
		w_RTCMHarness rtcm;
		rtcm.setName("rtcm");
		rtcm.setConfig(&cfg, &config["rtcm"]);
		assert(rtcm.loadConfig());
		assert(rtcm.link(&instances));
		assert(rtcm.check());
		auto *pMavStreamin = static_cast<d_MavlinkStream *>(instances.findDataObject("mavlink"));
		if (!testEncoding)
		{
			return;
		}

		uint64_t cursor = 0;
		unsigned sequence = 0;
		const vector<unsigned> lengths = {1, 179, 180, 181, 359, 360, 400,
			539, 540, 541, 719, 720, 721, 900, 1029};
		// Two passes also exercise the five-bit sequence number wrapping.
		for (unsigned iteration = 0; iteration < lengths.size() * 2; ++iteration)
		{
			const unsigned length = lengths[iteration % lengths.size()];
			RTCM_MSG correction;
			correction.init();
			correction.m_nB = length;
			for (size_t i = 0; i < length; ++i)
			{
				correction.m_pB[i] = static_cast<uint8_t>(i + iteration);
			}
			assert(rtcm.writeMavlink(&correction));
			Messages queued;
			const uint64_t next = pMavStreamin->getEncodedMsgs(queued, cursor);
			assert(next > cursor);
			cursor = next;
			const bool fragmented = length > 180 && length <= 720;
			const unsigned expectedPackets = (length + 179) / 180 +
				(fragmented && length < 720 && length % 180 == 0);
			assert(queued.size() == expectedPackets);
			size_t offset = 0;
			for (size_t i = 0; i < queued.size(); ++i)
			{
				mavlink_gps_rtcm_data_t fragment{};
				mavlink_msg_gps_rtcm_data_decode(&queued[i], &fragment);
				const unsigned seq = fragmented ? sequence : (sequence + i) & 31;
				assert(fragment.flags == ((seq << 3) | (fragmented ? 1 | (i << 1) : 0)));
				assert(fragment.len == std::min<size_t>(180, length - offset));
				assert(memcmp(fragment.data, correction.m_pB + offset, fragment.len) == 0);
				offset += fragment.len;
			}
			assert(offset == length);
			sequence = (sequence + (fragmented ? 1 : expectedPackets)) & 31;

			d_MavlinkStream receiver;
			RTCMAssembly assembly;
			receiver.get<MavGpsRTCMData>()->addCbRecv(RTCMAssembly::receive, &assembly);
			// Fragment IDs allow caller-side assembly even when those frames arrive out of order.
			if (fragmented)
			{
				std::reverse(queued.begin(), queued.end());
			}
			mavlink_message_t parser{};
			mavlink_message_t decoded{};
			mavlink_status_t parserStatus{};
			mavlink_status_t status{};
			for (const auto &encoded : queued)
			{
				uint8_t bytes[MAVLINK_MAX_PACKET_LEN];
				const size_t nBytes = mavlink_msg_to_send_buffer(bytes, &encoded);
				unsigned complete = 0;
				for (size_t i = 0; i < nBytes; ++i)
				{
					if (mavlink_frame_char_buffer(&parser, &parserStatus, bytes[i], &decoded,
					        &status) == MAVLINK_FRAMING_OK)
					{
						assert(receiver.decode(decoded));
						++complete;
					}
				}
				assert(complete == 1);
			}
			assert(assembly.m_callbacks == expectedPackets && assembly.m_received == 0);
			assert(assembly.m_bytes == vector<uint8_t>(correction.m_pB, correction.m_pB + length));
			assert(receiver.getEncodedMsgs(queued) == 0 && queued.empty());
			assert(pMavStreamin->getEncodedMsgs(queued, cursor) == cursor && queued.empty());
		}
		RTCM_MSG invalid;
		invalid.init();
		assert(!rtcm.writeMavlink(nullptr));
		assert(!rtcm.writeMavlink(&invalid));
		invalid.m_nB = kRTCMBufferSize + 1;
		assert(!rtcm.writeMavlink(&invalid));
	}
}

#endif

void runMavlinkConsumerTests(bool testEncoding)
{
#ifdef WITH_ARDUPILOT
	testAutopilotStreams(testEncoding);
	testRTCMStreams(testEncoding);
#endif
}
