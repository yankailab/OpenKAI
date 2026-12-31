// Run with test/run_byte_packet_tests.py --can-only after a WITH_PROTOCOL build.

#include "../../src/Protocol/w_SocketCAN.h"
#include "../../src/Protocol/w_USRCANET.h"

#include <atomic>
#include <cassert>
#include <cerrno>
#include <fcntl.h>

namespace
{
	using namespace kai;

	class w_FailingCANThread : public w_Thread
	{
	public:
		bool startThread(void *(*pStart)(void *), void *pArg) override
		{
			m_bAttempted = true;
			m_setState = thread_run;
			return false;
		}

		bool m_bAttempted = false;
	};

	template <class Codec>
	class w_CANWorkerHarness : public Codec
	{
	public:
		~w_CANWorkerHarness() override
		{
			this->stop();
		}

		using Codec::getThread;

		bool sendFrame(void) override
		{
			m_sendThread = pthread_self();
			++m_nSends;
			return Codec::sendFrame();
		}

		bool readFrame(void) override
		{
			m_readThread = pthread_self();
			++m_nReads;
			return Codec::readFrame();
		}

		void setStreams(d_CANFrameStream *pStreamin, d_CANFrameStream *pStreamout)
		{
			this->m_pCANframein = pStreamin;
			this->m_pCANframeout = pStreamout;
		}

		w_FailingCANThread *failWorker(bool bRead)
		{
			w_Thread *&pThread = bRead ? this->m_pTr : this->m_pT;
			delete pThread;
			w_FailingCANThread *pFailure = new w_FailingCANThread();
			pThread = pFailure;
			pThread->setName(bRead ? "threadR" : "thread");
			return pFailure;
		}

		size_t passes(bool bRead) const
		{
			return bRead ? m_nReads.load() : m_nSends.load();
		}

		void waitPasses(bool bRead, size_t previous)
		{
			const uint64_t deadline = getTns() + 2 * kNsPerSec;
			while (passes(bRead) <= previous && getTns() < deadline)
			{
				::usleep(1000);
			}
			assert(passes(bRead) > previous);
		}

		void waitPaused(bool bRead)
		{
			const uint64_t deadline = getTns() + 2 * kNsPerSec;
			while (getTns() < deadline)
			{
				const size_t previous = passes(bRead);
				::usleep(30000);
				if (passes(bRead) == previous)
				{
					return;
				}
			}
			assert(false);
		}

		void assertSeparateWorkers(void)
		{
			assert(m_sendThread != 0 && m_readThread != 0);
			assert(!pthread_equal(m_sendThread.load(), m_readThread.load()));
		}

	private:
		std::atomic<size_t> m_nReads{0};
		std::atomic<size_t> m_nSends{0};
		std::atomic<pthread_t> m_sendThread{0};
		std::atomic<pthread_t> m_readThread{0};
	};

	class w_CANetHarness : public w_CANWorkerHarness<w_USRCANET>
	{
	public:
		void setBytes(d_BytePacketStream *pStreamin, d_BytePacketStream *pStreamout)
		{
			m_pBpStreamin = pStreamin;
			m_pBpStreamout = pStreamout;
		}

		void attachStreams(d_CANFrameStream &in, d_CANFrameStream &out, d_BytePacketStream &bytesIn,
		                   d_BytePacketStream &bytesOut)
		{
			setStreams(&in, &out);
			setBytes(&bytesIn, &bytesOut);
		}
	};

	class w_SocketCANHarness : public w_CANWorkerHarness<w_SocketCAN>
	{
	public:
		void attach(int fd)
		{
			m_socket = fd;
			m_bOpened = true;
		}

		void attachStreams(d_CANFrameStream &in, d_CANFrameStream &out, d_BytePacketStream &bytesIn,
		                   d_BytePacketStream &bytesOut)
		{
			setStreams(&in, &out);
		}
	};

	class w_UnopenedSocketCANHarness : public w_SocketCANHarness
	{
	public:
		bool open(void) override
		{
			return false;
		}
	};

	void configure(w_ModuleBase &codec, JsonCfg &cfg)
	{
		const string className = dynamic_cast<w_SocketCAN *>(&codec) ? "w_SocketCAN" : "w_USRCANET";
		cfg.setJson({{"codec", {
			{"class", className},
			{"thread", {{"fps", 500}}}, {"threadR", {{"fps", 500}}}
		}}});
		codec.setName("codec");
		codec.setConfig(&cfg, &(*cfg.getJson())["codec"]);
		assert(codec.loadConfig());
		assert(codec.saveConfig(false));
		assert((*cfg.getJson())["codec"]["threadR"]["fps"] == 500);
	}

	CAN_FRAME frame(uint32_t id, uint8_t length, uint64_t tStamp, bool bExtended = false,
	                bool bRTR = false)
	{
		CAN_FRAME result;
		result.m_id = id;
		result.m_nData = length;
		result.m_tStamp = tStamp;
		result.m_bExtended = bExtended;
		result.m_bRTR = bRTR;
		for (uint8_t i = 0; i < length; ++i)
		{
			result.m_pData[i] = i + 10;
		}
		return result;
	}

	void assertFrame(const CAN_FRAME &actual, const CAN_FRAME &expected)
	{
		assert(actual.m_id == expected.m_id);
		assert(actual.m_nData == expected.m_nData);
		assert(actual.m_bExtended == expected.m_bExtended);
		assert(actual.m_bRTR == expected.m_bRTR);
		assert(actual.m_tStamp > 0);
		assert(memcmp(actual.m_pData, expected.m_pData, expected.m_nData) == 0);
	}

	void append(vector<uint8_t> &bytes, const vector<uint8_t> &suffix)
	{
		bytes.insert(bytes.end(), suffix.begin(), suffix.end());
	}

	void testCANetFrames(void)
	{
		d_BytePacketStream bytesIn;
		d_BytePacketStream bytesOut;
		d_CANFrameStream framesIn;
		d_CANFrameStream framesOut;
		JsonCfg cfg;
		w_CANetHarness codec;
		configure(codec, cfg);
		codec.setStreams(&framesIn, &framesOut);
		codec.setBytes(&bytesIn, &bytesOut);

		const vector<CAN_FRAME> expected{
			frame(0x123, 2, 100), frame(0x1abcde, 8, 101, true), frame(0x456, 0, 102, false, true)
		};
		// Stream revision timestamps may be newer than individual frame timestamps.
		framesIn.add(expected, 10000);
		assert(codec.sendFrame());
		assert(!codec.sendFrame());
		vector<BYTE_PACKET> packets;
		bytesOut.get(packets);
		assert(packets.size() == expected.size());
		assert(packets[0].m_vB == vector<uint8_t>({2, 0, 0, 1, 0x23, 10, 11, 0, 0, 0, 0, 0, 0}));
		assert(packets[1].m_vB ==
		       vector<uint8_t>({0x88, 0, 0x1a, 0xbc, 0xde, 10, 11, 12, 13, 14, 15, 16, 17}));
		assert(packets[2].m_vB == vector<uint8_t>({0x40, 0, 0, 4, 0x56, 0, 0, 0, 0, 0, 0, 0, 0}));

		const vector<uint8_t> &first = packets[0].m_vB;
		bytesIn.add({{vector<uint8_t>(first.begin(), first.begin() + 5), getTns()}});
		assert(!codec.readFrame());
		vector<uint8_t> tail(first.begin() + 5, first.end());
		append(tail, packets[1].m_vB);
		vector<uint8_t> malformed = first;
		malformed[0] = 9;
		append(tail, malformed);
		malformed[0] = 0x12;
		append(tail, malformed);
		malformed = first;
		malformed[1] = 0x20;
		append(tail, malformed);
		append(tail, packets[2].m_vB);
		tail.insert(tail.end(), first.begin(), first.begin() + 2);
		bytesIn.add({{tail, getTns()}});
		assert(codec.readFrame());
		assert(!codec.readFrame());
		vector<CAN_FRAME> decoded;
		framesOut.get(decoded);
		assert(decoded.size() == expected.size());
		for (size_t i = 0; i < decoded.size(); ++i)
		{
			assertFrame(decoded[i], expected[i]);
			if (i > 0)
			{
				assert(decoded[i].m_tStamp > decoded[i - 1].m_tStamp);
			}
		}
		const uint64_t lastStamp = decoded.back().m_tStamp;
		bytesIn.add({{vector<uint8_t>(first.begin() + 2, first.end()), getTns()}});
		assert(codec.readFrame());
		assert(!codec.readFrame());
		assert(!codec.readFrame());
		framesOut.get(decoded, lastStamp);
		assert(decoded.size() == 1);
		assertFrame(decoded[0], expected[0]);

		framesIn.add({frame(0x321, 9, 103), frame(0x800, 1, 104), frame(0x321, 1, 105)}, 10001);
		assert(codec.sendFrame());
		assert(!codec.sendFrame());
		bytesOut.get(packets);
		assert(packets.size() == 4);
		assert(packets.back().m_vB[0] == 1 && packets.back().m_vB[3] == 3 &&
		       packets.back().m_vB[4] == 0x21);
	}

	void socketPair(int (&fd)[2])
	{
		assert(::socketpair(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK, 0, fd) == 0);
	}

	void testCANetReconnect(void)
	{
		const vector<uint8_t> oldRecord{2, 0, 0, 1, 0x23, 10, 11, 0, 0, 0, 0, 0, 0};
		const vector<uint8_t> newRecord{0x88, 0, 0x1a, 0xbc, 0xde, 10, 11, 12, 13, 14, 15, 16, 17};
		const uint64_t generations[][2] = {{11, 12}, {0, 12}, {11, 0}};
		for (const auto &generation : generations)
		{
			for (size_t partial = 1; partial < kCANETBufferSize; ++partial)
			{
				for (bool readBeforeReconnect : {false, true})
				{
					d_BytePacketStream bytesIn;
					d_CANFrameStream framesOut;
					JsonCfg cfg;
					w_CANetHarness codec;
					configure(codec, cfg);
					codec.setStreams(nullptr, &framesOut);
					codec.setBytes(&bytesIn, nullptr);

					vector<uint8_t> oldBytes = oldRecord;
					oldBytes.insert(oldBytes.end(), oldRecord.begin(), oldRecord.begin() + partial);
					bytesIn.add({{oldBytes, 1, generation[0]}});
					if (readBeforeReconnect)
					{
						assert(codec.readFrame());
					}

					// Preserve the complete old record even when both sessions arrive in one batch.
					vector<uint8_t> newBytes = newRecord;
					append(newBytes, newRecord);
					newBytes.insert(newBytes.end(), newRecord.begin(), newRecord.begin() + partial);
					bytesIn.add({{newBytes, 2, generation[1]}});
					assert(codec.readFrame());
					assert(!codec.readFrame());
					vector<CAN_FRAME> decoded;
					framesOut.get(decoded);
					assert(decoded.size() == 3);
					assertFrame(decoded[0], frame(0x123, 2, 1));
					assertFrame(decoded[1], frame(0x1abcde, 8, 1, true));
					assertFrame(decoded[2], frame(0x1abcde, 8, 1, true));

					// Equal generations retain the new session's fragmented record.
					bytesIn.add({{vector<uint8_t>(newRecord.begin() + partial, newRecord.end()), 3,
					              generation[1]}});
					assert(codec.readFrame());
					assert(!codec.readFrame());
					framesOut.get(decoded);
					assert(decoded.size() == 4);
					assertFrame(decoded[3], frame(0x1abcde, 8, 1, true));
				}
			}
		}
	}

	void testSocketCANframes(void)
	{
		int fd[2];
		socketPair(fd);
		d_CANFrameStream framesIn;
		d_CANFrameStream framesOut;
		w_SocketCANHarness codec;
		codec.attach(fd[0]);
		codec.setStreams(&framesIn, &framesOut);
		const vector<CAN_FRAME> expected{
			frame(0x123, 2, 100), frame(0x1abcde, 8, 101, true), frame(0x456, 0, 102, false, true)
		};
		framesIn.add(expected, 10000);
		assert(codec.sendFrame());
		assert(!codec.sendFrame());
		for (const CAN_FRAME &item : expected)
		{
			can_frame wire{};
			assert(::read(fd[1], &wire, sizeof(wire)) == sizeof(wire));
			const uint32_t flags =
			    (item.m_bExtended ? CAN_EFF_FLAG : 0) | (item.m_bRTR ? CAN_RTR_FLAG : 0);
			assert(wire.can_id == (item.m_id | flags));
			assert(wire.len == item.m_nData);
			assert(memcmp(wire.data, item.m_pData, item.m_nData) == 0);
			assert(::write(fd[1], &wire, sizeof(wire)) == sizeof(wire));
			assert(codec.readFrame());
		}
		assert(!codec.readFrame());
		vector<CAN_FRAME> decoded;
		framesOut.get(decoded);
		assert(decoded.size() == expected.size());
		for (size_t i = 0; i < decoded.size(); ++i)
		{
			assertFrame(decoded[i], expected[i]);
			if (i > 0)
			{
				assert(decoded[i].m_tStamp > decoded[i - 1].m_tStamp);
			}
		}

		can_frame malformed{};
		malformed.can_id = 0x321;
		assert(::write(fd[1], &malformed, sizeof(malformed) - 1) == sizeof(malformed) - 1);
		assert(!codec.readFrame());
		malformed.len = 9;
		assert(::write(fd[1], &malformed, sizeof(malformed)) == sizeof(malformed));
		assert(!codec.readFrame());
		malformed.len = 1;
		malformed.can_id = CAN_ERR_FLAG | 1;
		assert(::write(fd[1], &malformed, sizeof(malformed)) == sizeof(malformed));
		assert(!codec.readFrame());
		framesOut.get(decoded);
		assert(decoded.size() == 3);

		framesIn.add({frame(0x321, 9, 103), frame(0x800, 1, 104), frame(0x321, 1, 105)}, 10001);
		assert(codec.sendFrame());
		assert(!codec.sendFrame());
		can_frame wire{};
		assert(::read(fd[1], &wire, sizeof(wire)) == sizeof(wire));
		assert(wire.can_id == 0x321 && wire.len == 1 && wire.data[0] == 10);
		assert(::read(fd[1], &wire, sizeof(wire)) == -1 &&
		       (errno == EAGAIN || errno == EWOULDBLOCK));
		::close(fd[1]);
	}

	void testSocketCANretry(void)
	{
		int fd[2];
		socketPair(fd);
		d_CANFrameStream framesIn;
		w_SocketCANHarness codec;
		codec.attach(fd[0]);
		codec.setStreams(&framesIn, nullptr);
		can_frame filler{};
		filler.can_id = 0x7ff;
		size_t filled = 0;
		while (::write(fd[0], &filler, sizeof(filler)) == sizeof(filler))
		{
			assert(++filled < 10000);
		}
		assert(filled > 0 && (errno == EAGAIN || errno == EWOULDBLOCK));
		assert(::read(fd[1], &filler, sizeof(filler)) == sizeof(filler));
		assert(filler.can_id == 0x7ff);
		--filled;

		// Only one frame fits before EAGAIN. Both have the same timestamp, so
		// retaining the failed suffix is required after the cursor advances.
		framesIn.add({frame(0x101, 1, 200), frame(0x102, 1, 200)}, 10000);
		assert(!codec.sendFrame());
		framesIn.add({frame(0x103, 1, 201)}, 10001);
		for (size_t i = 0; i < filled; ++i)
		{
			assert(::read(fd[1], &filler, sizeof(filler)) == sizeof(filler));
			assert(filler.can_id == 0x7ff);
		}

		assert(codec.sendFrame());
		codec.sendFrame();
		assert(!codec.sendFrame());
		for (uint32_t id : {0x101, 0x102, 0x103})
		{
			can_frame wire{};
			assert(::read(fd[1], &wire, sizeof(wire)) == sizeof(wire));
			assert(wire.can_id == id && wire.len == 1 && wire.data[0] == 10);
		}
		assert(::read(fd[1], &filler, sizeof(filler)) == -1 &&
		       (errno == EAGAIN || errno == EWOULDBLOCK));
		::close(fd[1]);
	}

	void testCANlinks(void)
	{
		JsonCfg cfg;
		cfg.setJson({
			{"framesIn", {{"class", "d_CANFrameStream"}}},
		             {"framesOut", {{"class", "d_CANFrameStream"}}},
		             {"bytesIn", {{"class", "d_BytePacketStream"}}},
		             {"bytesOut", {{"class", "d_BytePacketStream"}}},
		             {"codec", json::object()}
		});
		InstanceMgr instances;
		json &config = *cfg.getJson();
		for (const string name : {"framesIn", "framesOut", "bytesIn", "bytesOut"})
		{
			assert(instances.addDataObject(name, &cfg, &config[name]));
		}
		assert(instances.initAll());
		const json send{{"class", "w_USRCANET"},
		                {"d_CANFrameStreamIn", "framesIn"},
		                {"d_BytePacketStreamOut", "bytesOut"}};
		const json receive{{"class", "w_USRCANET"},
		                   {"d_CANFrameStreamOut", "framesOut"},
		                   {"d_BytePacketStreamIn", "bytesIn"}};
		for (const json &links : {send, receive})
		{
			config["codec"] = links;
			w_USRCANET codec;
			codec.setName("codec");
			codec.setConfig(&cfg, &config["codec"]);
			assert(codec.loadConfig());
			assert(codec.link(&instances));
			assert(codec.saveConfig(false));
			for (auto item = links.begin(); item != links.end(); ++item)
			{
				assert(config["codec"][item.key()] == item.value());
			}
		}
		config["codec"] = send;
		config["codec"]["d_CANFrameStreamIn"] = "bytesIn";
		w_USRCANET invalid;
		invalid.setName("codec");
		invalid.setConfig(&cfg, &config["codec"]);
		assert(invalid.loadConfig());
		assert(!invalid.link(&instances));
		config["codec"] = {{"class", "w_USRCANET"}, {"d_CANFrameStreamIn", "framesIn"}};
		assert(!invalid.link(&instances));

		for (const string key : {"d_CANFrameStreamIn", "d_CANFrameStreamOut"})
		{
			config["codec"] = {{"class", "w_SocketCAN"}, {key, "framesIn"}};
			w_SocketCAN codec;
			codec.setName("codec");
			codec.setConfig(&cfg, &config["codec"]);
			assert(codec.loadConfig());
			assert(codec.link(&instances));
			config["codec"][key] = "bytesIn";
			assert(!codec.link(&instances));
		}
	}

	template <class Codec>
	void assertStopped(Codec &codec)
	{
		const uint64_t started = getTns();
		codec.stop();
		assert(getTns() - started < kNsPerSec);
		assert(codec.bStopped() && !codec.bRun());
		assert(codec.getThread("thread")->bStopped());
		assert(codec.getThread("threadR")->bStopped());
	}

	template <class Codec>
	void exerciseWorkers(Codec &codec)
	{
		assert(codec.start());
		codec.waitPasses(false, 0);
		codec.waitPasses(true, 0);
		codec.assertSeparateWorkers();

		codec.getThread("thread")->pause();
		codec.waitPaused(false);
		const size_t pausedSends = codec.passes(false);
		codec.waitPasses(true, codec.passes(true));
		assert(codec.passes(false) == pausedSends);
		codec.getThread("threadR")->pause();
		codec.waitPaused(true);
		const size_t pausedReads = codec.passes(true);
		codec.getThread("thread")->run();
		codec.waitPasses(false, pausedSends);
		assert(codec.passes(true) == pausedReads);

		codec.pause();
		codec.waitPaused(false);
		codec.waitPaused(true);
		const size_t sends = codec.passes(false);
		const size_t reads = codec.passes(true);
		codec.resume();
		codec.waitPasses(false, sends);
		codec.waitPasses(true, reads);
		assertStopped(codec);
	}

	template <class Codec>
	void testStartRollback(void)
	{
		for (const bool bRead : {false, true})
		{
			d_CANFrameStream framesIn;
			d_CANFrameStream framesOut;
			d_BytePacketStream bytesIn;
			d_BytePacketStream bytesOut;
			JsonCfg cfg;
			Codec codec;
			configure(codec, cfg);
			codec.attachStreams(framesIn, framesOut, bytesIn, bytesOut);
			w_FailingCANThread *pFailure = codec.failWorker(bRead);
			assert(!codec.start());
			assert(pFailure->m_bAttempted);
			assertStopped(codec);
		}
	}

	void testCANworkers(void)
	{
		d_BytePacketStream bytesIn;
		d_BytePacketStream bytesOut;
		d_CANFrameStream framesIn;
		d_CANFrameStream framesOut;
		JsonCfg canetCfg;
		w_CANetHarness canet;
		configure(canet, canetCfg);
		canet.setBytes(&bytesIn, &bytesOut);
		canet.setStreams(&framesIn, &framesOut);
		framesIn.add({frame(0x123, 2, 100)});
		bytesIn.add({{{2, 0, 0, 1, 0x23, 10, 11, 0, 0, 0, 0, 0, 0}, getTns()}});
		exerciseWorkers(canet);
		vector<BYTE_PACKET> packets;
		bytesOut.get(packets);
		assert(packets.size() == 1);
		vector<CAN_FRAME> decoded;
		framesOut.get(decoded);
		assert(decoded.size() == 1);

		int fd[2];
		socketPair(fd);
		d_CANFrameStream socketFramesOut;
		JsonCfg socketCfg;
		w_SocketCANHarness socketCodec;
		configure(socketCodec, socketCfg);
		socketCodec.attach(fd[0]);
		socketCodec.setStreams(&framesIn, &socketFramesOut);
		can_frame wire{};
		wire.can_id = 0x456;
		assert(::write(fd[1], &wire, sizeof(wire)) == sizeof(wire));
		exerciseWorkers(socketCodec);
		assert(::read(fd[1], &wire, sizeof(wire)) == sizeof(wire));
		assert(wire.can_id == 0x123);
		socketFramesOut.get(decoded);
		assert(decoded.size() == 1 && decoded[0].m_id == 0x456);
		::close(fd[1]);

		JsonCfg unopenedCfg;
		w_UnopenedSocketCANHarness unopened;
		configure(unopened, unopenedCfg);
		unopened.setStreams(&framesIn, &framesOut);
		assert(unopened.start());
		::usleep(5000);
		assertStopped(unopened);
		testStartRollback<w_CANetHarness>();
		testStartRollback<w_UnopenedSocketCANHarness>();
	}
}

void runCANStreamTests(void)
{
	testCANetFrames();
	testCANetReconnect();
	testSocketCANframes();
	testSocketCANretry();
	testCANlinks();
	testCANworkers();
}
