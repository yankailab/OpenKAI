// Run with ../run_byte_packet_tests.py after building the WITH_PROTOCOL target.

#include "../../src/Protocol/w_JSONBase.h"
#include "../../src/Instance/JsonCfg.h"
#ifdef WITH_ACTUATOR
#include "../../src/Actuator/w_ActuatorBase.h"
#endif
#ifdef USE_MAVLINK
#include "../../src/Protocol/w_Mavlink.h"
#endif

#include <atomic>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

void runCANStreamTests();
void runBytePacketStreamTests();
void runDataObjStreamTests();
void runMavlinkStreamTests(bool testEncoding);
void runMavlinkConsumerTests(bool testEncoding);

namespace kai
{
	void runBytePacketTransportTests();

	template <class T>
	class w_PacketTest : public T
	{
	public:
		w_PacketTest(d_BytePacketStream *pStreamin, d_BytePacketStream *pStreamout = nullptr)
		{
			this->m_pBpStreamin = pStreamin;
			this->m_pBpStreamout = pStreamout;
		}

		bool check(void) override
		{
			// Exercise parsers without starting module worker threads.
			return this->m_pBpStreamin || this->m_pBpStreamout;
		}

		bool readCommand(PROTOCOL_CMD *pCmd)
		{
			return this->readCMD(pCmd);
		}

		bool readJson(string *pText)
		{
			return this->recvJson(pText);
		}

#ifdef USE_MAVLINK
		bool readMavlink(mavlink_message_t *pMsg)
		{
			return this->readMessage(pMsg);
		}
#endif
	};

	void addText(d_BytePacketStream &stream, const string &text)
	{
		stream.add({{vector<uint8_t>(text.begin(), text.end()), getTns()}});
	}

	void testJsonConfigOrder()
	{
		// The depth and RGB links have distinct positions. Unknown subtrees keep their
		// own lexical order even if they contain names used by another module.
		const string expected =
		    "{\n"
		    "  \"class\": {\n"
		    "    \"/d_RGBFrameDepthOut\": \"disabled\",\n"
		    "    \"/a\": false,\n"
		    "    \"d_RGBFrameDepthOut\": \"depth\",\n"
		    "    \"d_RGBFrameOut\": \"rgb\",\n"
		    "    \"sn\": \"sensor\",\n"
		    "    \"class\": \"w_Orbbec\",\n"
		    "    \"opaque\": {\n"
		    "      \"a\": 1,\n"
		    "      \"id\": 2\n"
		    "    },\n"
		    "    \"thread\": {\n"
		    "      \"fps\": 30,\n"
		    "      \"bLog\": false\n"
		    "    }\n"
		    "  }\n"
		    "}";
		JsonCfg config;
		config.setNdumpSpace(2);
		assert(config.parseStr(expected));
		const auto original = *config.getJson();
		assert(config.getStr() == expected);
		assert(*config.getJson() == original);

		// A class prefix alone does not give OpenKAI ownership of a field.
		const json unknown = {{"class", "w_External"}, {"thread", {{"fps", 7}, {"a", 2}}}};
		config.setJson(unknown);
		assert(config.getStr() == unknown.dump(2));
	}

#ifdef WITH_ACTUATOR
	void testActuatorReplyOrder()
	{
		d_BytePacketStream output;
		w_PacketTest<w_JSONBase> endpoint(nullptr, &output);
		w_ActuatorBase actuator;
		actuator.setName("motor");
		json request = {{"cmd", "setConfig"},
		                {"requestId", {{"id", 3}, {"a", 1}}},
		                {"config", {{"aErr", false}, {"id", 7}}}};
		actuator.jsonCmd(request, &endpoint);

		vector<BYTE_PACKET> packets;
		output.get(packets);
		assert(packets.size() == 1);
		const string text(packets[0].m_vB.begin(), packets[0].m_vB.end());
		const auto reply = json::parse(text);
		assert(reply.at("bSuccess") == false);
		assert(reply.at("error") == "Unknown or read-only parameter: id");
		assert(text.find(R"("config":{"id":)") != string::npos);
		assert(text.find(R"("status":{"id":)") != string::npos);
		assert(text.find(R"("requestId":{"a":1,"id":3})") != string::npos);

		// An unknown key that sorts before the read-only field still wins.
		request["config"]["A"] = 0;
		actuator.jsonCmd(request, &endpoint);
		output.get(packets);
		assert(packets.size() == 2);
		const auto &bytes = packets.back().m_vB;
		assert(json::parse(bytes).at("error") == "Unknown or read-only parameter: A");

		// A direct send of the same value is an arbitrary user payload.
		assert(endpoint.sendJson(reply));
		output.get(packets);
		assert(packets.size() == 3);
		const auto &payload = packets.back().m_vB;
		assert(string(payload.begin(), payload.end()) == reply.dump());
	}
#endif

	void testJsonPackets(void)
	{
		d_BytePacketStream input;
		d_BytePacketStream output;
		w_PacketTest<w_JSONBase> reader(&input, &output);
		w_PacketTest<w_JSONBase> observer(&input);
		string text;
		addText(input, "{\"n\":1}E");
		assert(!reader.readJson(&text));
		assert(text == "{\"n\":1}E");

		addText(input, "OJ{\"n\":2}EOJ{\"n\":3}E");
		assert(reader.readJson(&text));
		assert(text == "{\"n\":1}");
		text.clear();
		assert(reader.readJson(&text));
		assert(text == "{\"n\":2}");
		text.clear();
		assert(!reader.readJson(&text));
		assert(text == "{\"n\":3}E");

		addText(input, "OJ");
		assert(reader.readJson(&text));
		assert(text == "{\"n\":3}");
		text.clear();
		assert(!reader.readJson(&text));
		assert(!reader.readJson(&text));
		assert(text.empty());

		// Another consumer independently sees all messages already read above.
		assert(observer.readJson(&text));
		assert(text == "{\"n\":1}");
		text.clear();
		assert(observer.readJson(&text));
		assert(text == "{\"n\":2}");
		text.clear();
		assert(observer.readJson(&text));
		assert(text == "{\"n\":3}");

		json message = {{"cmd", "test"}};
		assert(reader.sendJson(message));
		vector<BYTE_PACKET> packets;
		output.get(packets);
		assert(packets.size() == 1);
		assert(string(packets[0].m_vB.begin(), packets[0].m_vB.end()) == message.dump());
	}

	void testBinaryPackets(void)
	{
		d_BytePacketStream input;
		w_PacketTest<w_ProtocolBase> reader(&input);
		PROTOCOL_CMD cmd;
		cmd.clear();
		input.add({{{kPBBegin, 7, 2}, getTns()}});
		assert(!reader.readCommand(&cmd));

		// A split header followed by a complete frame and a partial next frame.
		input.add({{{0, 11, 12, kPBBegin, 8, 0, 0, kPBBegin, 9, 1, 0}, getTns()}});
		assert(reader.readCommand(&cmd));
		assert(cmd.m_cmd == 7 && cmd.m_nPayload == 2);
		assert(cmd.m_pB[kPBHeaderSize] == 11 && cmd.m_pB[kPBHeaderSize + 1] == 12);
		cmd.clear();
		assert(reader.readCommand(&cmd));
		assert(cmd.m_cmd == 8 && cmd.m_nPayload == 0);
		cmd.clear();
		assert(!reader.readCommand(&cmd));

		input.add({{{42}, getTns()}});
		assert(reader.readCommand(&cmd));
		assert(cmd.m_cmd == 9 && cmd.m_nPayload == 1 && cmd.m_pB[kPBHeaderSize] == 42);
		cmd.clear();
		assert(!reader.readCommand(&cmd));
		assert(!reader.readCommand(&cmd));
	}

#ifdef USE_MAVLINK
	void testMavlinkPackets(void)
	{
		d_BytePacketStream input;
		w_PacketTest<w_Mavlink> receiver(&input);
		mavlink_message_t sent;
		mavlink_msg_heartbeat_pack(1, 2, &sent, MAV_TYPE_QUADROTOR,
			MAV_AUTOPILOT_ARDUPILOTMEGA, 0, 1234, MAV_STATE_ACTIVE);
		uint8_t encoded[MAVLINK_MAX_PACKET_LEN];
		const size_t length = mavlink_msg_to_send_buffer(encoded, &sent);
		const vector<uint8_t> frame(encoded, encoded + length);
		input.add({{vector<uint8_t>(frame.begin(), frame.begin() + 4), getTns()}});
		mavlink_message_t received;
		assert(!receiver.readMavlink(&received));
		vector<uint8_t> tail(frame.begin() + 4, frame.end());
		tail.insert(tail.end(), frame.begin(), frame.end());
		input.add({{tail, getTns()}});
		assert(receiver.readMavlink(&received));
		assert(received.msgid == MAVLINK_MSG_ID_HEARTBEAT && received.sysid == 1 &&
		       received.compid == 2);
		assert(receiver.readMavlink(&received));
		assert(received.msgid == MAVLINK_MSG_ID_HEARTBEAT);
		assert(!receiver.readMavlink(&received));
		assert(!receiver.readMavlink(&received));
	}

	class w_MavlinkWorkerHarness : public w_Mavlink
	{
	public:
		~w_MavlinkWorkerHarness() override
		{
			joinWorkers();
		}

		void joinWorkers(void)
		{
			if (m_pT)
			{
				m_pT->stop();
			}
			if (m_pTr)
			{
				m_pTr->stop();
			}
			if (m_pT)
			{
				m_pT->join();
			}
			if (m_pTr)
			{
				m_pTr->join();
			}
		}

		uint64_t sendCursor() const
		{
			return m_tLastMavStreamIn;
		}

		uint64_t receiveCursor() const
		{
			return m_tLastBpStreamIn;
		}
	};

	void countDecodedHeartbeat(void *, void *pContext)
	{
		++*static_cast<std::atomic<int> *>(pContext);
	}

	void testMavlinkWorkers(bool testEncoding)
	{
		JsonCfg cfg;
		cfg.setJson({
		    {"bytesIn", {{"class", "d_BytePacketStream"}}},
		    {"bytesOut", {{"class", "d_BytePacketStream"}}},
		    {"mavlink", {{"class", "d_MavlinkStream"}}},
		    {"codec", {{"class", "w_Mavlink"},
		               {"d_BytePacketStreamIn", "bytesIn"}, {"d_BytePacketStreamOut", "bytesOut"},
		               {"d_MavlinkStreamOut", "mavlink"},
		               {"thread", {{"fps", 500}}}, {"threadR", {{"fps", 500}}},
		               {"devSystemID", 1}, {"devComponentID", 2}, {"iMavComm", MAVLINK_COMM_1}}},
		});
		InstanceMgr instances;
		json &config = *cfg.getJson();
		for (const string name : {"bytesIn", "bytesOut", "mavlink"})
		{
			assert(instances.addDataObject(name, &cfg, &config[name]));
		}
		assert(instances.initAll());
		auto *pBytesout = static_cast<d_BytePacketStream *>(instances.findDataObject("bytesIn"));
		auto *pBytesin = static_cast<d_BytePacketStream *>(instances.findDataObject("bytesOut"));
		auto *pMavStreamin = static_cast<d_MavlinkStream *>(instances.findDataObject("mavlink"));
		std::atomic<int> heartbeats{0};
		pMavStreamin->get<MavHeartbeat>()->addCbRecv(countDecodedHeartbeat, &heartbeats);
		w_MavlinkWorkerHarness codec;
		codec.setName("codec");
		codec.setConfig(&cfg, &config["codec"]);
		assert(codec.loadConfig());
		assert(codec.link(&instances));

		if (testEncoding)
		{
			mavlink_command_long_t servo{};
			servo.target_system = 1;
			servo.target_component = 2;
			servo.command = MAV_CMD_DO_SET_SERVO;
			servo.param1 = 1;
			servo.param2 = 1200;
			pMavStreamin->add<MavCommandLong>(servo, 255, 190);
		}
		const size_t expectedPackets = testEncoding ? 1 : 0;
		mavlink_message_t heartbeat{};
		mavlink_msg_heartbeat_pack(1, 2, &heartbeat, MAV_TYPE_QUADROTOR,
		                           MAV_AUTOPILOT_ARDUPILOTMEGA, 0, 99, MAV_STATE_ACTIVE);
		uint8_t frame[MAVLINK_MAX_PACKET_LEN];
		const size_t length = mavlink_msg_to_send_buffer(frame, &heartbeat);
		pBytesout->add({{vector<uint8_t>(frame, frame + 4), getTns()}});
		const uint64_t receiveTimestamp = getTns();
		pBytesout->add({{vector<uint8_t>(frame + 4, frame + length), receiveTimestamp}});
		assert(codec.start());

		vector<BYTE_PACKET> packets;
		const uint64_t deadline = getTns() + 2 * kNsPerSec;
		do
		{
			pBytesin->get(packets);
			if (packets.size() == expectedPackets && heartbeats == 1)
			{
				break;
			}
			::usleep(1000);
		} while (getTns() < deadline);
		// Leave both workers running through idle polls to catch replay and cursor mixups.
		::usleep(50000);
		codec.joinWorkers();
		pBytesin->get(packets);
		assert(packets.size() == expectedPackets && heartbeats == 1);
		assert(pMavStreamin->get<MavHeartbeat>()->get().custom_mode == 99);
		assert(codec.receiveCursor() == receiveTimestamp);
		assert((codec.sendCursor() > 0) == testEncoding);
		for (size_t packetIdx = 0; packetIdx < packets.size(); ++packetIdx)
		{
			mavlink_message_t parser{};
			mavlink_message_t decoded{};
			mavlink_status_t parserStatus{};
			mavlink_status_t status{};
			bool complete = false;
			for (uint8_t byte : packets[packetIdx].m_vB)
			{
				complete |=
				    mavlink_frame_char_buffer(&parser, &parserStatus, byte, &decoded, &status) == 1;
			}
			assert(complete && decoded.msgid == MAVLINK_MSG_ID_COMMAND_LONG);
			mavlink_command_long_t command{};
			mavlink_msg_command_long_decode(&decoded, &command);
			assert(command.command == MAV_CMD_DO_SET_SERVO);
			assert(command.param1 == 1 && command.param2 == 1200);
			assert(decoded.sysid == 255 && decoded.compid == 190);
			assert(command.target_system == 1 && command.target_component == 2);
		}
	}
#endif
}

#ifdef USE_WSSERVER
namespace kai
{
	void runBytePacketWebSocketTests(void);
}
#endif

int main(int argc, char **argv)
{
	if (argc > 1 && std::string(argv[1]) == "--streams-only")
	{
		runDataObjStreamTests();
		runBytePacketStreamTests();
		std::cout << "d_DataObjStream timestamp, storage, and concurrency regressions passed\n";
		return 0;
	}
	if (argc > 1 && std::string(argv[1]) == "--can-only")
	{
		runCANStreamTests();
		std::cout << "CAN stream codecs and worker regressions passed\n";
		return 0;
	}
#ifdef USE_MAVLINK
	const bool byteOnly = argc > 1 && std::string(argv[1]) == "--byte-only";
	const bool receiveOnly = argc > 1 && std::string(argv[1]) == "--mavlink-receive-only";
	if (!byteOnly)
	{
		runMavlinkStreamTests(!receiveOnly);
		runMavlinkConsumerTests(!receiveOnly);
		kai::testMavlinkPackets();
		kai::testMavlinkWorkers(!receiveOnly);
	}
	if (receiveOnly)
	{
		std::cout << "MAVLink receive, configuration, and parser regressions passed; "
		             "outbound encoding and fragment retention were not tested\n";
		return 0;
	}
	if (argc > 1 && std::string(argv[1]) == "--mavlink-only")
	{
		std::cout << "d_MavlinkStream storage, codec, and consumer regressions passed\n";
		return 0;
	}
#else
	const bool byteOnly = true;
	if (argc > 1 && (std::string(argv[1]) == "--mavlink-only" ||
	                 std::string(argv[1]) == "--mavlink-receive-only"))
	{
		std::cerr << "MAVLink tests require a build with USE_MAVLINK=ON\n";
		return 1;
	}
#endif
	runDataObjStreamTests();
	runBytePacketStreamTests();
	kai::runBytePacketTransportTests();
#ifdef USE_WSSERVER
	kai::runBytePacketWebSocketTests();
#endif
	kai::testJsonPackets();
	kai::testJsonConfigOrder();
#ifdef WITH_ACTUATOR
	kai::testActuatorReplyOrder();
#endif
	kai::testBinaryPackets();
	runCANStreamTests();
	std::cout
	    << (byteOnly
	               ? "d_DataObjStream, byte transport, and non-MAVLink protocol regressions passed\n"
	               : "d_DataObjStream and d_MavlinkStream storage, transport, protocol, and consumer regressions passed\n");
	return 0;
}
