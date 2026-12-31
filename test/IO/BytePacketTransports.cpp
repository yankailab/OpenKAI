#include "../../src/IO/w_IOBase.h"

// Keep single-pass checks alongside tests that start both transport workers.
#define private public
#include "../../src/IO/w_TCPClient.h"
#include "../../src/IO/w_UDP.h"
#include "../../src/IO/w_SerialPort.h"
#undef private
#include "../../src/IO/w_TCPServer.h"

#include <atomic>
#include <cassert>
#include <poll.h>

namespace
{
	using namespace kai;

	class w_FailingThread : public w_Thread
	{
	public:
		bool startThread(void *(*pStart)(void *), void *pArg) override
		{
			// pthread_create failure leaves a requested run state to clean up.
			m_setState = thread_run;
			return false;
		}
	};

	class w_LifecycleHarness : public w_IOBase
	{
	public:
		using w_IOBase::getThread;

		void failWorker(bool bRead)
		{
			w_Thread *&pThread = bRead ? m_pTr : m_pT;
			delete pThread;
			pThread = new w_FailingThread();
			pThread->setName(bRead ? "threadR" : "thread");
		}
	};

	template <class Transport>
	class w_DuplexTransportHarness : public Transport
	{
	public:
		~w_DuplexTransportHarness() override
		{
			this->stop();
		}

		using Transport::getThread;

		bool open(void) override
		{
			const bool opened = Transport::open();
			++m_nOpens;
			return opened;
		}

		size_t openAttempts(void) const
		{
			return m_nOpens.load();
		}

		void readPackets(void) override
		{
			Transport::readPackets();
			++m_nReads;
		}

		void writePackets(void) override
		{
			Transport::writePackets();
			++m_nWrites;
		}

		size_t readPasses(void) const
		{
			return m_nReads.load();
		}

		size_t writePasses(void) const
		{
			return m_nWrites.load();
		}

		void waitPasses(bool bRead, size_t previous)
		{
			const uint64_t deadline = getTns() + 2 * kNsPerSec;
			while ((bRead ? readPasses() : writePasses()) <= previous && getTns() < deadline)
			{
				::usleep(1000);
			}
			assert((bRead ? readPasses() : writePasses()) > previous);
		}

		void pauseWorker(bool bRead)
		{
			getThread(bRead ? "threadR" : "thread")->pause();
			const uint64_t deadline = getTns() + 2 * kNsPerSec;
			while (getTns() < deadline)
			{
				size_t previous = bRead ? readPasses() : writePasses();
				::usleep(30000);
				if ((bRead ? readPasses() : writePasses()) == previous)
				{
					return;
				}
			}
			assert(false);
		}

	private:
		std::atomic<size_t> m_nOpens{0};
		std::atomic<size_t> m_nReads{0};
		std::atomic<size_t> m_nWrites{0};
	};

	class w_TCPTransportHarness : public w_DuplexTransportHarness<w_TCPClient>
	{
	public:
		void configurePeer(uint16_t port)
		{
			m_strAddr = "127.0.0.1";
			m_port = port;
		}

		void attach(int fd, d_BytePacketStream *pStreamin, d_BytePacketStream *pStreamout)
		{
			m_socket = fd;
			m_pBpStreamin = pStreamin;
			m_pBpStreamout = pStreamout;
			m_ioStatus = io_opened;
		}

		bool hasPartialWrite(void)
		{
			return m_iWrite > 0 && m_iWrite < m_bpWrite.m_vB.size();
		}
	};

	class w_UDPTransportHarness : public w_DuplexTransportHarness<w_UDP>
	{
	public:
		void configurePort(uint16_t port)
		{
			m_portLocal = port;
		}

		void attach(int fd, d_BytePacketStream *pStreamin, d_BytePacketStream *pStreamout)
		{
			m_socket = fd;
			m_pBpStreamin = pStreamin;
			m_pBpStreamout = pStreamout;
			m_ioStatus = io_opened;
		}

		void setPeer(const sockaddr_in &peer)
		{
			m_sAddrRemote = peer;
		}
	};

	class w_SerialTransportHarness : public w_DuplexTransportHarness<w_SerialPort>
	{
	public:
		void attach(const string &port, d_BytePacketStream *pStreamin,
		            d_BytePacketStream *pStreamout)
		{
			m_port = port;
			m_pBpStreamin = pStreamin;
			m_pBpStreamout = pStreamout;
		}

		bool hasPartialWrite(void)
		{
			return m_iWrite > 0 && m_iWrite < m_bpWrite.m_vB.size();
		}
	};

	class w_TCPServerHarness : public w_TCPServer
	{
	public:
		void port(uint16_t value)
		{
			m_listenPort = value;
		}

		int descriptor(void) const
		{
			return m_socket;
		}
	};

	template <class Transport>
	void configureWorkers(Transport &transport, JsonCfg &cfg, const string &className)
	{
		cfg.setJson({{"class", className}, {"name", "duplex-test"},
		             {"thread", {{"fps", 250}}}, {"threadR", {{"fps", 500}}}});
		transport.setConfig(&cfg, cfg.getJson());
		assert(transport.loadConfig());
		w_Thread *pWrite = transport.getThread("thread");
		w_Thread *pRead = transport.getThread("threadR");
		assert(pWrite && pRead && pWrite != pRead);
		assert(pWrite->getTargetFPS() == 250);
		assert(pRead->getTargetFPS() == 500);
		assert(transport.saveConfig(false));
		assert((*cfg.getJson())["thread"]["fps"] == 250);
		assert((*cfg.getJson())["threadR"]["fps"] == 500);
	}

	vector<uint8_t> payload(size_t nBytes)
	{
		vector<uint8_t> bytes(nBytes);
		for (size_t i = 0; i < nBytes; ++i)
		{
			bytes[i] = static_cast<uint8_t>(i % 251);
		}
		return bytes;
	}

	void appendAvailable(int fd, vector<uint8_t> &bytes)
	{
		uint8_t buf[8192];
		ssize_t nBytes;
		while ((nBytes = ::read(fd, buf, sizeof(buf))) > 0)
		{
			bytes.insert(bytes.end(), buf, buf + nBytes);
		}
		assert(nBytes < 0 && (errno == EAGAIN || errno == EWOULDBLOCK));
	}

	vector<uint8_t> streamBytes(d_BytePacketStream &stream)
	{
		vector<BYTE_PACKET> packets;
		stream.get(packets);
		vector<uint8_t> bytes;
		for (const BYTE_PACKET &packet : packets)
		{
			bytes.insert(bytes.end(), packet.m_vB.begin(), packet.m_vB.end());
		}
		return bytes;
	}

	int boundDatagram(sockaddr_in &addr)
	{
		const int fd = ::socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, IPPROTO_UDP);
		assert(fd >= 0);
		addr = {};
		addr.sin_family = AF_INET;
		addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		assert(::bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == 0);
		socklen_t size = sizeof(addr);
		assert(::getsockname(fd, reinterpret_cast<sockaddr *>(&addr), &size) == 0);
		return fd;
	}

	void waitStreamBytes(d_BytePacketStream &stream, const vector<uint8_t> &expected)
	{
		const uint64_t deadline = getTns() + 2 * kNsPerSec;
		while (streamBytes(stream) != expected && getTns() < deadline)
		{
			::usleep(1000);
		}
		assert(streamBytes(stream) == expected);
	}

	void waitPeerBytes(int fd, const vector<uint8_t> &expected)
	{
		vector<uint8_t> received;
		const uint64_t deadline = getTns() + 3 * kNsPerSec;
		while (received.size() < expected.size() && getTns() < deadline)
		{
			appendAvailable(fd, received);
			::usleep(1000);
		}
		assert(received == expected);
	}

	template <class Transport>
	void stopWorkers(Transport &transport)
	{
		const uint64_t started = getTns();
		transport.stop();
		assert(getTns() - started < kNsPerSec);
		assert(transport.bStopped());
		assert(!transport.bRun());
		assert(transport.getThread("thread")->bStopped());
		assert(transport.getThread("threadR")->bStopped());
	}

	template <class Transport>
	void exerciseDuplexWorkers(Transport &transport, int peerFd,
	                           d_BytePacketStream &in, d_BytePacketStream &out, bool bBackpressure)
	{
		assert(transport.start());
		transport.waitPasses(true, 0);
		transport.waitPasses(false, 0);

		transport.pauseWorker(false);
		size_t pausedWrites = transport.writePasses();
		vector<uint8_t> sent = payload(1000);
		vector<uint8_t> received = payload(750);
		in.add({{sent, getTns()}});
		assert(::write(peerFd, received.data(), received.size()) ==
		       static_cast<ssize_t>(received.size()));
		waitStreamBytes(out, received);
		assert(transport.writePasses() == pausedWrites);
		vector<uint8_t> unexpected;
		appendAvailable(peerFd, unexpected);
		assert(unexpected.empty());

		transport.pauseWorker(true);
		size_t pausedReads = transport.readPasses();
		vector<uint8_t> suffix{99, 98, 97};
		assert(::write(peerFd, suffix.data(), suffix.size()) ==
		       static_cast<ssize_t>(suffix.size()));
		transport.getThread("thread")->run();
		waitPeerBytes(peerFd, sent);
		assert(transport.readPasses() == pausedReads);
		assert(streamBytes(out) == received);
		transport.getThread("threadR")->run();
		received.insert(received.end(), suffix.begin(), suffix.end());
		waitStreamBytes(out, received);

		if (bBackpressure)
		{
			// Leave a payload larger than the socket/PTY buffers pending on TX.
			sent = payload(256 * 1024);
			in.add({{sent, getTns()}});
			pollfd descriptor{peerFd, POLLIN, 0};
			assert(::poll(&descriptor, 1, 2000) == 1);
			const size_t previousWrites = transport.writePasses();
			transport.waitPasses(false, previousWrites + 2);
			assert(::write(peerFd, suffix.data(), suffix.size()) ==
			       static_cast<ssize_t>(suffix.size()));
			received.insert(received.end(), suffix.begin(), suffix.end());
			waitStreamBytes(out, received);
			waitPeerBytes(peerFd, sent);
		}

		transport.pause();
		transport.pauseWorker(true);
		transport.pauseWorker(false);
		size_t previousReads = transport.readPasses();
		size_t previousWrites = transport.writePasses();
		transport.resume();
		transport.waitPasses(true, previousReads);
		transport.waitPasses(false, previousWrites);

		// Joining both paused workers must wake them without another I/O pass.
		transport.pauseWorker(true);
		transport.pauseWorker(false);
		previousReads = transport.readPasses();
		previousWrites = transport.writePasses();
		stopWorkers(transport);
		assert(transport.readPasses() == previousReads);
		assert(transport.writePasses() == previousWrites);
	}

	template <class Transport>
	void exerciseSingleDirection(Transport &transport, int peerFd,
	                             d_BytePacketStream &stream, bool bRead)
	{
		assert(transport.start());
		assert(transport.getThread("thread")->bRun());
		assert(transport.getThread("threadR")->bRun());
		vector<uint8_t> bytes = payload(750);
		if (bRead)
		{
			assert(::write(peerFd, bytes.data(), bytes.size()) ==
			       static_cast<ssize_t>(bytes.size()));
			waitStreamBytes(stream, bytes);
			assert(transport.writePasses() == 0);
		}
		else
		{
			stream.add({{bytes, getTns()}});
			waitPeerBytes(peerFd, bytes);
			assert(transport.readPasses() == 0);
		}
		stopWorkers(transport);
	}

	void testThreadConfigurationAndStartup(void)
	{
		JsonCfg cfg;
		cfg.setJson({{"class", "w_IOBase"}, {"name", "legacy-thread-test"},
					 {"thread", {{"fps", 77}}}});
		w_LifecycleHarness transport;
		transport.setConfig(&cfg, cfg.getJson());
		assert(transport.loadConfig());
		assert(transport.getThread("thread")->getTargetFPS() == 77);
		assert(transport.getThread("threadR")->getTargetFPS() == 77);
		assert(transport.saveConfig(false));
		assert((*cfg.getJson())["threadR"]["fps"] == 77);

		for (bool bRead : {false, true})
		{
			assert(transport.loadConfig());
			transport.failWorker(bRead);
			assert(!transport.start());
			assert(transport.bStopped());
			assert(!transport.bRun());
			assert(!transport.getThread("thread")->bRun());
			assert(!transport.getThread("threadR")->bRun());
		}
	}

	void testThreadedTCP(void)
	{
		for (int mode = 0; mode < 3; ++mode)
		{
			int sockets[2];
			assert(::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, sockets) == 0);
			int nSendBuf = 4096;
			assert(::setsockopt(sockets[0], SOL_SOCKET, SO_SNDBUF, &nSendBuf, sizeof(nSendBuf)) ==
			       0);
			JsonCfg cfg;
			d_BytePacketStream in;
			d_BytePacketStream out;
			w_TCPTransportHarness transport;
			configureWorkers(transport, cfg, "w_TCPClient");
			transport.attach(sockets[0], mode == 2 ? nullptr : &in, mode == 1 ? nullptr : &out);
			if (mode == 0)
			{
				exerciseDuplexWorkers(transport, sockets[1], in, out, true);
			}
			else
			{
				exerciseSingleDirection(transport, sockets[1], mode == 2 ? out : in, mode == 2);
			}
			::close(sockets[1]);
		}
	}

	void testThreadedUDP(void)
	{
		for (int mode = 0; mode < 3; ++mode)
		{
			sockaddr_in local;
			sockaddr_in peer;
			const int fd = boundDatagram(local);
			const int peerFd = boundDatagram(peer);
			assert(::connect(peerFd, reinterpret_cast<sockaddr *>(&local), sizeof(local)) == 0);
			JsonCfg cfg;
			d_BytePacketStream in;
			d_BytePacketStream out;
			w_UDPTransportHarness transport;
			configureWorkers(transport, cfg, "w_UDP");
			transport.attach(fd, mode == 2 ? nullptr : &in, mode == 1 ? nullptr : &out);
			transport.setPeer(peer);
			if (mode == 0)
			{
				exerciseDuplexWorkers(transport, peerFd, in, out, false);
			}
			else
			{
				exerciseSingleDirection(transport, peerFd, mode == 2 ? out : in, mode == 2);
			}
			::close(peerFd);
		}
	}

	template <class Transport>
	void waitOpenAttempt(Transport &transport)
	{
		const uint64_t deadline = getTns() + 2 * kNsPerSec;
		while (transport.openAttempts() == 0 && getTns() < deadline)
		{
			::usleep(1000);
		}
		assert(transport.openAttempts() > 0);
		assert(!transport.bOpen());
		assert(transport.bRun());
	}

	template <class Transport>
	void waitOpen(Transport &transport)
	{
		const uint64_t deadline = getTns() + 3 * kNsPerSec;
		while (!transport.bOpen() && getTns() < deadline)
		{
			::usleep(1000);
		}
		assert(transport.bOpen());
		assert(transport.openAttempts() >= 2);
	}

	void testUDPStartupRetry(void)
	{
		sockaddr_in local;
		const int occupied = boundDatagram(local);
		JsonCfg cfg;
		d_BytePacketStream out;
		w_UDPTransportHarness transport;
		configureWorkers(transport, cfg, "w_UDP");
		transport.attach(-1, nullptr, &out);
		transport.setIOStatus(io_closed);
		transport.configurePort(ntohs(local.sin_port));
		assert(transport.start());
		waitOpenAttempt(transport);
		::close(occupied);
		waitOpen(transport);

		sockaddr_in peer;
		const int peerFd = boundDatagram(peer);
		const vector<uint8_t> bytes = payload(512);
		assert(::sendto(peerFd, bytes.data(), bytes.size(), 0,
		                reinterpret_cast<sockaddr *>(&local),
		                sizeof(local)) == static_cast<ssize_t>(bytes.size()));
		waitStreamBytes(out, bytes);
		stopWorkers(transport);
		::close(peerFd);
	}

	void testTCPStartupRetry(void)
	{
		const int listener = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
		assert(listener >= 0);
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		assert(::bind(listener, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0);
		socklen_t size = sizeof(address);
		assert(::getsockname(listener, reinterpret_cast<sockaddr *>(&address), &size) == 0);

		JsonCfg cfg;
		d_BytePacketStream out;
		w_TCPTransportHarness transport;
		configureWorkers(transport, cfg, "w_TCPClient");
		transport.attach(-1, nullptr, &out);
		transport.setIOStatus(io_closed);
		transport.configurePeer(ntohs(address.sin_port));
		assert(transport.start());
		waitOpenAttempt(transport); // Bound but not listening: the first connect is refused.
		assert(::listen(listener, 1) == 0);
		waitOpen(transport);
		const int peerFd = ::accept(listener, nullptr, nullptr);
		assert(peerFd >= 0);
		const vector<uint8_t> bytes = payload(512);
		assert(::send(peerFd, bytes.data(), bytes.size(), MSG_NOSIGNAL) ==
		       static_cast<ssize_t>(bytes.size()));
		waitStreamBytes(out, bytes);
		stopWorkers(transport);
		::close(peerFd);
		::close(listener);
	}

	void testTCPServerSetupRetry(void)
	{
		const int occupied = ::socket(AF_INET, SOCK_STREAM, 0);
		assert(occupied >= 0);
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		assert(::bind(occupied, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0);
		socklen_t size = sizeof(address);
		assert(::getsockname(occupied, reinterpret_cast<sockaddr *>(&address), &size) == 0);
		int unrelated = -1;
		{
			w_TCPServerHarness server;
			server.port(ntohs(address.sin_port));
			for (int i = 0; i < 3; ++i)
			{
				assert(!server.setup());
				assert(server.descriptor() == -1);
			}
			// Reusing a failed attempt's descriptor must not let destruction close it.
			unrelated = ::open("/dev/null", O_RDONLY);
			assert(unrelated >= 0);
		}
		assert(::fcntl(unrelated, F_GETFD) >= 0);
		::close(unrelated);
		::close(occupied);

		w_TCPServerHarness recovered;
		recovered.port(ntohs(address.sin_port));
		assert(recovered.setup());
		const int fd = recovered.descriptor();
		assert(fd >= 0);
		assert(recovered.setup() && recovered.descriptor() == fd);
		int accepting = 0;
		size = sizeof(accepting);
		assert(::getsockopt(fd, SOL_SOCKET, SO_ACCEPTCONN, &accepting, &size) == 0 && accepting);
	}

	void testThreadedSerial(void)
	{
		for (int mode = 0; mode < 3; ++mode)
		{
			const int master = ::posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
			assert(master >= 0);
			assert(::grantpt(master) == 0);
			assert(::unlockpt(master) == 0);
			char *pSlave = ::ptsname(master);
			assert(pSlave);
			JsonCfg cfg;
			d_BytePacketStream in;
			d_BytePacketStream out;
			w_SerialTransportHarness transport;
			configureWorkers(transport, cfg, "w_SerialPort");
			transport.attach(pSlave, mode == 2 ? nullptr : &in, mode == 1 ? nullptr : &out);
			assert(transport.open());
			if (mode == 0)
			{
				exerciseDuplexWorkers(transport, master, in, out, true);
			}
			else
			{
				exerciseSingleDirection(transport, master, mode == 2 ? out : in, mode == 2);
			}
			::close(master);
		}
	}

	void testTCP(void)
	{
		int sockets[2];
		assert(::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, sockets) == 0);
		int nSendBuf = 4096;
		assert(::setsockopt(sockets[0], SOL_SOCKET, SO_SNDBUF, &nSendBuf, sizeof(nSendBuf)) == 0);
		d_BytePacketStream in;
		d_BytePacketStream out;
		w_TCPTransportHarness transport;
		transport.attach(sockets[0], &in, &out);

		vector<uint8_t> received = payload(1500);
		assert(::write(sockets[1], received.data(), received.size()) ==
		       static_cast<ssize_t>(received.size()));
		transport.readPackets();
		assert(streamBytes(out) == received);

		vector<uint8_t> expected = payload(256 * 1024);
		in.add({{expected, getTns()}});
		transport.writePackets();
		assert(transport.hasPartialWrite());
		vector<uint8_t> suffix{99, 98, 97};
		in.add({{suffix, getTns()}});
		expected.insert(expected.end(), suffix.begin(), suffix.end());

		received.clear();
		for (int i = 0; i < 10000 && received.size() < expected.size(); ++i)
		{
			appendAvailable(sockets[1], received);
			transport.writePackets();
		}
		appendAvailable(sockets[1], received);
		assert(received == expected);
		transport.writePackets();
		appendAvailable(sockets[1], received);
		assert(received == expected);

		::close(sockets[1]);
		transport.readPackets();
		assert(!transport.bOpen());
	}

	void testTCPConnectionGeneration(void)
	{
		const int listener = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
		assert(listener >= 0);
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		assert(::bind(listener, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0);
		socklen_t size = sizeof(address);
		assert(::getsockname(listener, reinterpret_cast<sockaddr *>(&address), &size) == 0);
		assert(::listen(listener, 1) == 0);

		d_BytePacketStream out;
		w_TCPTransportHarness transport;
		transport.attach(-1, nullptr, &out);
		transport.setIOStatus(io_closed);
		transport.configurePeer(ntohs(address.sin_port));
		uint64_t lastStamp = 0;
		for (uint64_t generation = 1; generation <= 2; ++generation)
		{
			assert(transport.open());
			const int peer = ::accept(listener, nullptr, nullptr);
			assert(peer >= 0);
			const vector<uint8_t> bytes = payload(1500);
			assert(::send(peer, bytes.data(), bytes.size(), MSG_NOSIGNAL) ==
			       static_cast<ssize_t>(bytes.size()));
			vector<BYTE_PACKET> packets;
			vector<uint8_t> received;
			const uint64_t deadline = getTns() + kNsPerSec;
			do
			{
				transport.readPackets();
				out.get(packets, lastStamp);
				received.clear();
				for (const BYTE_PACKET &packet : packets)
				{
					assert(packet.m_connectionGeneration == generation);
					received.insert(received.end(), packet.m_vB.begin(), packet.m_vB.end());
				}
			} while (received.size() < bytes.size() && getTns() < deadline);
			assert(received == bytes);
			lastStamp = packets.back().m_tStamp;
			::close(peer);
			const uint64_t closeDeadline = getTns() + kNsPerSec;
			do
			{
				transport.readPackets();
			} while (transport.bOpen() && getTns() < closeDeadline);
			assert(!transport.bOpen());
		}
		::close(listener);
	}

	void testUDP(void)
	{
		sockaddr_in local;
		sockaddr_in peer;
		const int fd = boundDatagram(local);
		const int peerFd = boundDatagram(peer);
		d_BytePacketStream in;
		d_BytePacketStream out;
		w_UDPTransportHarness transport;
		transport.attach(fd, &in, &out);

		vector<uint8_t> first = payload(4096);
		vector<uint8_t> second{3, 2, 1};
		assert(::sendto(peerFd, first.data(), first.size(), 0,
		                reinterpret_cast<sockaddr *>(&local),
		                sizeof(local)) == static_cast<ssize_t>(first.size()));
		assert(::sendto(peerFd, second.data(), second.size(), 0,
		                reinterpret_cast<sockaddr *>(&local),
		                sizeof(local)) == static_cast<ssize_t>(second.size()));
		transport.readPackets();
		vector<BYTE_PACKET> packets;
		out.get(packets);
		assert(packets.size() == 2);
		assert(packets[0].m_vB == first && packets[1].m_vB == second);

		in.add({{first, getTns()}});
		in.add({{second, getTns()}});
		transport.writePackets();
		uint8_t buf[8192];
		ssize_t nBytes = ::recv(peerFd, buf, sizeof(buf), 0);
		assert(nBytes == static_cast<ssize_t>(first.size()));
		assert(vector<uint8_t>(buf, buf + nBytes) == first);
		nBytes = ::recv(peerFd, buf, sizeof(buf), 0);
		assert(nBytes == static_cast<ssize_t>(second.size()));
		assert(vector<uint8_t>(buf, buf + nBytes) == second);
		transport.writePackets();
		assert(::recv(peerFd, buf, sizeof(buf), 0) < 0);
		assert(errno == EAGAIN || errno == EWOULDBLOCK);
		::close(peerFd);
	}

	void testSerial(void)
	{
		const int master = ::posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
		assert(master >= 0);
		assert(::grantpt(master) == 0);
		assert(::unlockpt(master) == 0);
		char *pSlave = ::ptsname(master);
		assert(pSlave);
		d_BytePacketStream in;
		d_BytePacketStream out;
		w_SerialTransportHarness transport;
		transport.attach(pSlave, &in, &out);
		assert(transport.open());

		vector<uint8_t> expected = payload(1500);
		assert(::write(master, expected.data(), expected.size()) ==
		       static_cast<ssize_t>(expected.size()));
		for (int i = 0; i < 100 && streamBytes(out).size() < expected.size(); ++i)
		{
			transport.readPackets();
			::usleep(1000);
		}
		assert(streamBytes(out) == expected);

		expected = payload(128 * 1024);
		in.add({{expected, getTns()}});
		transport.writePackets();
		assert(transport.hasPartialWrite());
		vector<uint8_t> received;
		for (int i = 0; i < 10000 && received.size() < expected.size(); ++i)
		{
			appendAvailable(master, received);
			transport.writePackets();
		}
		appendAvailable(master, received);
		assert(received == expected);
		transport.writePackets();
		appendAvailable(master, received);
		assert(received == expected);
		::close(master);
	}
}

namespace kai
{
	void runBytePacketTransportTests(void)
	{
		testTCP();
		testTCPConnectionGeneration();
		testUDP();
		testSerial();
		testThreadConfigurationAndStartup();
		testThreadedTCP();
		testThreadedUDP();
		testUDPStartupRetry();
		testTCPStartupRetry();
		testTCPServerSetupRetry();
		testThreadedSerial();
	}
}
