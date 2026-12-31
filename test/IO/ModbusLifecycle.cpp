#include "IO/w_ADIOEBYTE.h"
#include "Instance/InstanceMgr.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <thread>
#include <atomic>
#include <future>
#include <poll.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace
{
    using namespace kai;

    void require(bool condition, const string &message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }

    template <class Predicate>
    void waitFor(Predicate predicate, const string &message)
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (!predicate() && std::chrono::steady_clock::now() < deadline)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        require(predicate(), message);
    }

    // Real libmodbus TCP peer, restricted to an ephemeral loopback port.
    class TcpDevice
    {
    public:
        explicit TcpDevice(uint16_t value)
        {
            m_context = modbus_new_tcp("127.0.0.1", 0);
            require(m_context != nullptr, "Cannot create TCP peer");
            m_mapping = modbus_mapping_new(1, 1, 1, 1);
            require(m_mapping != nullptr, "Cannot create TCP mapping");
            m_mapping->tab_registers[0] = value;
            modbus_set_indication_timeout(m_context, 0, 100000);
            modbus_set_byte_timeout(m_context, 0, 100000);
            m_listener = modbus_tcp_listen(m_context, 4);
            require(m_listener >= 0, "Cannot listen on loopback: " + string(strerror(errno)));
            sockaddr_in address{};
            socklen_t size = sizeof(address);
            require(getsockname(m_listener, reinterpret_cast<sockaddr *>(&address), &size) == 0,
                    "Cannot get loopback port");
            m_port = ntohs(address.sin_port);
            m_thread = std::thread(&TcpDevice::run, this);
        }

        ~TcpDevice()
        {
            m_run = false;
            if (m_thread.joinable())
            {
                m_thread.join();
            }
            ::close(m_listener);
            modbus_mapping_free(m_mapping);
            modbus_free(m_context);
        }

        int m_port = 0;
        std::atomic<int> m_connections{0};
        std::atomic<int> m_requests{0};
        std::atomic<bool> m_holdReply{false};

    private:
        void run()
        {
            int client = -1;
            uint8_t query[MODBUS_TCP_MAX_ADU_LENGTH];
            while (m_run)
            {
                pollfd descriptor{client < 0 ? m_listener : client, POLLIN, 0};
                if (poll(&descriptor, 1, 20) <= 0)
                {
                    continue;
                }
                if (client < 0)
                {
                    client = modbus_tcp_accept(m_context, &m_listener);
                    if (client >= 0)
                    {
                        ++m_connections;
                    }
                    continue;
                }
                const int size = modbus_receive(m_context, query);
                if (size <= 0)
                {
                    modbus_close(m_context);
                    client = -1;
                    continue;
                }
                ++m_requests;
                while (m_run && m_holdReply)
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                if (m_run)
                {
                    modbus_reply(m_context, query, size, m_mapping);
                }
            }
            if (client >= 0)
            {
                modbus_close(m_context);
            }
        }

        modbus_t *m_context = nullptr;
        modbus_mapping_t *m_mapping = nullptr;
        int m_listener = -1;
        std::atomic<bool> m_run{true};
        std::thread m_thread;
    };

    class SerialDevice
    {
    public:
        SerialDevice()
        {
            m_fd = posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
            require(m_fd >= 0 && grantpt(m_fd) == 0 && unlockpt(m_fd) == 0,
                    "Cannot create pseudo-terminal");
            m_port = ptsname(m_fd);
        }

        ~SerialDevice()
        {
            ::close(m_fd);
        }

        void expectRequest(w_Modbus &driver)
        {
            uint8_t request[] = {1, 3, 0, 0, 0, 1};
            // readRegisters waits for a reply before flushing. sendRawRequest
            // flushes immediately and may discard pending output on a PTY.
            auto reading = std::async(std::launch::async,
                                      [&driver]
                                      {
                                          uint16_t value = 0;
                                          return driver.readRegisters(1, 0, 1, &value);
                                      });
            pollfd descriptor{m_fd, POLLIN, 0};
            require(poll(&descriptor, 1, 500) == 1, "RTU request reached the wrong device");
            uint8_t received[8];
            require(::read(m_fd, received, sizeof(received)) == 8 &&
                        std::equal(request, request + sizeof(request), received),
                    "Invalid RTU request");
            require(reading.get() == -1, "A silent RTU peer unexpectedly replied");
        }

        string m_port;

    private:
        int m_fd = -1;
    };

    struct ThreadObservation
    {
        bool m_destroyed = false;
        bool m_joinedBeforeDestruction = false;
    };

    class w_ObservedThread : public w_Thread
    {
    public:
        w_ObservedThread(ThreadObservation &observation, bool controlledWorker)
            : m_observation(observation), m_controlledWorker(controlledWorker)
        {
        }

        ~w_ObservedThread() override
        {
            m_observation.m_destroyed = true;
            m_observation.m_joinedBeforeDestruction = joined();
            // Old drivers fail the assertion, but the test still owns cleanup.
            join();
        }

        bool joined() const
        {
            return m_threadID == 0;
        }

        bool startThread(void *(*worker)(void *), void *argument) override
        {
            if (!m_controlledWorker)
            {
                return w_Thread::startThread(worker, argument);
            }
            return w_Thread::startThread(waitForStop, this);
        }

    private:
        static void *waitForStop(void *argument)
        {
            auto *thread = static_cast<w_ObservedThread *>(argument);
            while (thread->bRun())
            {
                thread->sleepT(kNsPerSec);
            }
            return nullptr;
        }

        ThreadObservation &m_observation;
        bool m_controlledWorker;
    };

    template <class Driver>
    class w_DriverHarness : public Driver
    {
    public:
        w_DriverHarness(ThreadObservation &observation, bool controlledWorker = false)
            : m_observation(observation), m_controlledWorker(controlledWorker)
        {
        }

        w_ObservedThread *thread()
        {
            return static_cast<w_ObservedThread *>(this->getThread("thread"));
        }

    protected:
        w_Thread *createThread(json *config, const string &name) override
        {
            if (!config)
            {
                config = &((*this->m_pJ)[name] = json::object());
            }
            auto thread = std::make_unique<w_ObservedThread>(m_observation, m_controlledWorker);
            thread->setName(name);
            thread->setConfig(this->m_pJcfg, config);
            if (!thread->loadConfig())
            {
                return nullptr;
            }
            return thread.release();
        }

    private:
        ThreadObservation &m_observation;
        bool m_controlledWorker;
    };

    json driverConfig(const string &type, const string &port)
    {
        json config = {{"class", type}, {"thread", {{"fps", 100}}}};
        if (type == "w_Modbus")
        {
            config.update({{"modbusType", "RTU"}, {"rtuPort", port},
                           {"rtuBaud", 115200}, {"rtuParity", "N"}});
        }
        else
        {
            config["ports"] = json::array();
        }
        return config;
    }

    void configureTcp(w_Modbus &driver, int port)
    {
        driver.setType("TCP");
        driver.setTcpAddr("127.0.0.1");
        driver.setTcpPort(port);
        driver.setResponseTimeout(0, 250000);
    }

    void expectRegister(w_Modbus &driver, uint16_t expected)
    {
        uint16_t value = 0;
        require(driver.readRegisters(1, 0, 1, &value) == 1 && value == expected,
                "Read did not use the configured Modbus endpoint");
    }

    void reconfigure(const string &missingPort)
    {
        TcpDevice first(111);
        TcpDevice second(222);
        SerialDevice serialFirst;
        SerialDevice serialSecond;
        JsonCfg config;
        config.setJson({{"driver", driverConfig("w_Modbus", missingPort)}});
        w_Modbus driver;
        driver.setName("driver");
        driver.setConfig(&config, &(*config.getJson())["driver"]);
        require(driver.loadConfig(), "Initial configuration failed");
        configureTcp(driver, first.m_port);
        require(driver.start(), "Worker did not start");
        waitFor(
            [&driver]
            {
                return driver.bOpen();
            }, "Initial automatic connection failed");
        expectRegister(driver, 111);

        driver.close();
        driver.close();
        const int connections = first.m_connections;
        // Longer than several worker iterations: explicit close must stay closed.
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        require(!driver.bOpen() && first.m_connections == connections,
                "Worker reopened an explicitly closed connection");
        require(driver.writeRegister(1, 0, 7) == -1, "Closed bus accepted a transaction");
        configureTcp(driver, second.m_port);
        require(driver.open(), "New TCP endpoint did not open");
        expectRegister(driver, 222);
        require(driver.open(), "Repeated open failed");
        expectRegister(driver, 222);
        require(second.m_connections == 1, "Repeated open leaked an extra TCP connection");

        driver.close();
        driver.setType("RTU");
        driver.setRtuPort(serialFirst.m_port);
        driver.setRtuParity("N");
        driver.setRtuBaud(9600);
        driver.setRtuDataBits(8);
        driver.setRtuStopBits(1);
        require(driver.open(), "TCP to RTU switch failed");
        serialFirst.expectRequest(driver);
        driver.close();
        driver.setRtuPort(serialSecond.m_port);
        driver.setRtuBaud(19200);
        require(driver.open(), "New RTU device did not open");
        serialSecond.expectRequest(driver);
        driver.close();
        configureTcp(driver, first.m_port);
        require(driver.open(), "RTU to TCP switch failed");
        expectRegister(driver, 111);

        // Reloading JSON must preserve the running worker and explicit-close state.
        driver.close();
        auto &driverSettings = (*config.getJson())["driver"];
        driverSettings["modbusType"] = "TCP";
        driverSettings["tcpAddr"] = "127.0.0.1";
        driverSettings["tcpPort"] = second.m_port;
        require(driver.loadConfig(), "Running configuration reload failed");
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        require(!driver.bOpen(), "Reload reopened an explicitly closed bus");
        require(driver.open(), "Reloaded TCP connection failed");
        expectRegister(driver, 222);
        const int beforeReloadRetry = second.m_connections;
        uint16_t value = 0;
        require(driver.readRegisters(1, 99, 1, &value) == -1, "Expected error after reload");
        waitFor(
            [&second, &beforeReloadRetry, &driver]
            {
                return second.m_connections > beforeReloadRetry && driver.bOpen();
            },
            "Reload stopped the reconnect worker");
        expectRegister(driver, 222);
        driver.stop();
    }

    void configuration(const string &missingPort)
    {
        JsonCfg config;
        config.setJson({{"driver", driverConfig("w_Modbus", missingPort)}});
        auto &driverSettings = (*config.getJson())["driver"];
        driverSettings.erase("modbusType");
        driverSettings["type"] = "RTU"; // Legacy, direct class loading only.
        w_Modbus driver;
        driver.setName("driver");
        driver.setConfig(&config, &driverSettings);
        require(driver.loadConfig() && driver.getType() == "RTU",
                "Legacy transport was not loaded");
        require(driver.saveConfig(false) && driverSettings["modbusType"] == "RTU" &&
                    !driverSettings.contains("type"),
                "Save did not migrate the legacy transport key");
        driver.close();
        configureTcp(driver, 1502);
        driver.setRtuPort("/tmp/modbus-config-test");
        driver.setRtuParity("O");
        driver.setRtuBaud(38400);
        driver.setRtuDataBits(7);
        driver.setRtuStopBits(2);
        driver.setModbusDebug(true);
        driver.setErrReconnect(3);
        driver.setIntervalUsec(2345);
        driver.setResponseTimeout(2, 4567);
        driverSettings["type"] = "module";
        require(driver.saveConfig(false) && driverSettings["type"] == "module" &&
                    driverSettings["modbusType"] == "TCP",
                "Save corrupted the module discriminator");
        w_Modbus restored;
        restored.setName("driver");
        restored.setConfig(&config, &driverSettings);
        require(restored.loadConfig(), "Cannot reload saved configuration");
        uint32_t sec = 0;
        uint32_t usec = 0;
        restored.getResponseTimeout(sec, usec);
        require(restored.getType() == "TCP" && restored.getTcpAddr() == "127.0.0.1" &&
                    restored.getTcpPort() == 1502 &&
                    restored.getRtuPort() == "/tmp/modbus-config-test" &&
                    restored.getRtuParity() == "O" && restored.getRtuBaud() == 38400 &&
                    restored.getRtuDataBits() == 7 && restored.getRtuStopBits() == 2 &&
                    restored.getModbusDebug() && restored.getErrReconnect() == 3 &&
                    restored.getIntervalUsec() == 2345 && sec == 2 && usec == 4567,
                "Connection settings did not round-trip");
        driverSettings["type"] = "RTU";
        require(restored.loadConfig() && restored.getType() == "TCP",
                "Legacy key overrode modbusType");

        // Invalid settings must fail safely, without leaving an open context.
        restored.setType("unsupported");
        require(!restored.open() && !restored.bOpen(), "Invalid type was accepted");
        restored.setType("RTU");
        restored.setRtuParity("");
        require(!restored.open(), "Empty parity was accepted");
        restored.setRtuParity("N");
        restored.setRtuDataBits(9);
        require(!restored.open(), "Invalid data bits were accepted");
        restored.setRtuDataBits(8);
        restored.setRtuStopBits(0);
        require(!restored.open(), "Invalid stop bits were accepted");
        restored.setRtuStopBits(1);
        restored.setResponseTimeout(0, 1000000);
        require(!restored.open(), "Invalid timeout was accepted");
        restored.setResponseTimeout(0, 0);
        require(!restored.open(), "Zero timeout was accepted");
        restored.setResponseTimeout(0, 50000);
        restored.setType("TCP");
        restored.setTcpPort(65536);
        require(!restored.open(), "Invalid TCP port was accepted");
        restored.close();
    }

    void concurrentClose(const string &missingPort)
    {
        TcpDevice peer(333);
        JsonCfg config;
        config.setJson({{"driver", driverConfig("w_Modbus", missingPort)}});
        w_Modbus driver;
        driver.setName("driver");
        driver.setConfig(&config, &(*config.getJson())["driver"]);
        require(driver.loadConfig(), "Cannot configure concurrent driver");
        configureTcp(driver, peer.m_port);
        require(driver.open() && driver.start(), "Cannot start concurrent driver");

        peer.m_holdReply = true;
        auto reading = std::async(std::launch::async,
                                  [&driver]
                                  {
                                      uint16_t value = 0;
                                      return driver.readRegisters(1, 0, 1, &value);
                                  });
        waitFor(
            [&peer]
            {
                return peer.m_requests > 0;
            }, "Transaction never reached the peer");
        auto closing = std::async(std::launch::async,
                                  [&driver]
                                  {
                                      driver.close();
                                  });
        require(closing.wait_for(std::chrono::milliseconds(30)) == std::future_status::timeout,
                "close() did not wait for the active transaction");
        peer.m_holdReply = false;
        require(reading.get() == 1, "close() interrupted an active transaction");
        closing.get();
        require(!driver.bOpen(), "Concurrent close left the bus open");

        // Exercise I/O and status/settings reads while the caller swaps contexts.
        std::atomic<bool> run{true};
        auto polling = std::async(std::launch::async,
                                  [&run, &driver]
                                  {
                                      while (run)
                                      {
                                          uint16_t value = 0;
                                          driver.readRegisters(1, 0, 1, &value);
                                          driver.bOpen();
                                          driver.getTcpPort();
                                          std::this_thread::sleep_for(std::chrono::milliseconds(1));
                                      }
                                  });
        bool opened = true;
        for (int i = 0; i < 20; ++i)
        {
            driver.close();
            driver.setTcpPort(peer.m_port);
            opened = driver.open() && opened;
        }
        run = false;
        polling.get();
        require(opened, "Concurrent reconfiguration failed");
        driver.stop();
    }

    void reconnect(const string &missingPort)
    {
        TcpDevice peer(444);
        SerialDevice serial;
        JsonCfg config;
        config.setJson({{"driver", driverConfig("w_Modbus", missingPort)}});
        w_Modbus driver;
        driver.setName("driver");
        driver.setConfig(&config, &(*config.getJson())["driver"]);
        require(driver.loadConfig(), "Cannot configure disconnected driver");
        require(!driver.open(), "Missing serial device unexpectedly opened");
        require(driver.start(), "Cannot start disconnected driver");
        // A failed explicit open must still allow the worker to retry.
        driver.setRtuPort(serial.m_port);
        waitFor(
            [&driver]
            {
                return driver.bOpen();
            }, "Worker did not retry a failed explicit open");
        driver.close();
        configureTcp(driver, peer.m_port);
        require(driver.open(), "Cannot connect retry driver");
        expectRegister(driver, 444);
        // A Modbus exception counts as a transaction error and must trigger retry.
        uint16_t value = 0;
        require(driver.readRegisters(1, 99, 1, &value) == -1, "Expected illegal-address error");
        waitFor(
            [&peer, &driver]
            {
                return peer.m_connections >= 2 && driver.bOpen();
            },
            "Automatic reconnect failed");
        expectRegister(driver, 444);
        driver.close();
        const int connections = peer.m_connections;
        std::this_thread::sleep_for(std::chrono::milliseconds(1100));
        require(!driver.bOpen() && peer.m_connections == connections,
                "Explicit close did not cancel automatic retries");
        driver.stop();
    }

    template <class Driver>
    void stoppedDriver(const string &type, const string &port)
    {
        JsonCfg config;
        config.setJson({{"driver", driverConfig(type, port)}});
        ThreadObservation observation;
        w_DriverHarness<Driver> driver(observation);
        driver.setName("driver");
        driver.setConfig(&config, &(*config.getJson())["driver"]);
        require(driver.loadConfig(), type + " loadConfig failed");
        require(!driver.check(), type + " unexpectedly has a connected device");
        driver.stop(); // Safe before start, even with a failed hardware check.
        for (unsigned pass = 0; pass < 3; ++pass)
        {
            require(driver.start(), type + " could not start/restart");
            if (pass == 0)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            driver.stop();
            const bool stopped = !driver.thread()->bRun() && driver.thread()->joined();
            driver.thread()->join(); // Clean the old implementation before reporting failure.
            require(stopped, type + " stop() did not join its disconnected worker");
            driver.stop();
            require(driver.thread()->joined(), type + " repeated stop was not idempotent");
        }
    }

    template <class Driver>
    void destroyedDriver(const string &type, const string &port)
    {
        JsonCfg config;
        config.setJson({{"driver", driverConfig(type, port)}});
        ThreadObservation observation;
        // A cooperative test worker isolates destruction ordering from I/O.
        // Its late fallback join cannot race accesses to already-destroyed driver members.
        auto driver = std::make_unique<w_DriverHarness<Driver>>(observation, true);
        driver->setName("driver");
        driver->setConfig(&config, &(*config.getJson())["driver"]);
        require(driver->loadConfig(), type + " loadConfig failed");
        require(driver->start(), type + " start failed");
        driver.reset(); // Deliberately no explicit stop().
        require(observation.m_destroyed, type + " did not release its thread");
        require(observation.m_joinedBeforeDestruction,
                type + " destructor reached base thread destruction before joining its worker");
    }

    void managerLifecycle(const string &path, const string &port, bool busFirst)
    {
        const string bus = busFirst ? "a_bus" : "z_bus";
        const string io = busFirst ? "z_ebyte" : "a_ebyte";
        json config = {{"APP", {{"class", "InstanceMgr"}}},
                       {bus, driverConfig("w_Modbus", port)},
                       {io, driverConfig("w_ADIOEBYTE", port)}};
        config[io]["w_Modbus"] = bus;
        {
            std::ofstream output(path);
            output << config.dump();
        }
        for (unsigned pass = 0; pass < 10; ++pass)
        {
            InstanceMgr manager;
            require(manager.loadJsonFiles(path) && manager.createAll() && manager.initAll() &&
                        manager.linkAll() && manager.startAll(), "Native manager startup failed");
            if (pass == 0)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            // Remaining passes exercise start immediately followed by stop.
            manager.stopAll();
            manager.stopAll();
            manager.cleanAll();
            manager.cleanAll();
        }
    }
}

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        std::cerr << "Usage: modbus-lifecycle <case> <temporary-directory>\n";
        return 2;
    }
    const string test = argv[1];
    const string directory = argv[2];
    const string port = directory + "/nonexistent-serial-port";
    try
    {
        if (test == "stop-modbus")
        {
            stoppedDriver<kai::w_Modbus>("w_Modbus", port);
        }
        else if (test == "stop-ebyte")
        {
            stoppedDriver<kai::w_ADIOEBYTE>("w_ADIOEBYTE", port);
        }
        else if (test == "destroy-modbus")
        {
            destroyedDriver<kai::w_Modbus>("w_Modbus", port);
        }
        else if (test == "destroy-ebyte")
        {
            destroyedDriver<kai::w_ADIOEBYTE>("w_ADIOEBYTE", port);
        }
        else if (test == "manager-bus-first")
        {
            managerLifecycle(directory + "/config.json", port, true);
        }
        else if (test == "manager-ebyte-first")
        {
            managerLifecycle(directory + "/config.json", port, false);
        }
        else if (test == "reconfigure")
        {
            reconfigure(port);
        }
        else if (test == "configuration")
        {
            configuration(port);
        }
        else if (test == "concurrent-close")
        {
            concurrentClose(port);
        }
        else if (test == "reconnect")
        {
            reconnect(port);
        }
        else
        {
            throw std::runtime_error("Unknown test: " + test);
        }
        std::cout << "PASS: " << test << '\n';
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << "FAIL: " << test << ": " << error.what() << '\n';
        return 1;
    }
}
