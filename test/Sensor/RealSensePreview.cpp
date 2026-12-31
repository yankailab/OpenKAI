#ifdef OPENKAI_REALSENSE_PREVIEW_TEST
#include "../../src/Vision/RGBD/w_RealSense.h"

#include <librealsense2/hpp/rs_internal.hpp>
#include <cassert>
#include <iostream>
#include <thread>

namespace kai
{
    struct RealSensePreviewTestAccess
    {
        static void output(w_RealSense &driver, d_IMUStream &imu)
        {
            driver.m_pIMUout = &imu;
        }

        static void opened(w_RealSense &driver, bool value)
        {
            driver.m_bOpened = value;
        }

        static void frame(w_RealSense &driver, rs2::frame frame)
        {
            driver.receiveFrame(std::move(frame));
        }

        static bool config(w_RealSense &driver, const json &patch, json &errors)
        {
            return driver.applyConfig(patch, true, errors);
        }

        static json config(w_RealSense &driver)
        {
            return driver.configValues();
        }

        static json schema(w_RealSense &driver)
        {
            return driver.controlSchema();
        }

        static json values(w_RealSense &driver)
        {
            std::lock_guard<std::recursive_mutex> lock(driver.m_deviceMutex);
            return driver.imuValues();
        }

        // Inspect retained state to detect accidental reset/add calls while off.
        static IMUPreview::Snapshot retained(w_RealSense &driver)
        {
            std::lock_guard<std::mutex> lock(driver.m_imuPreviewMutex);
            return driver.m_imuPreview.snapshot();
        }
    };
}

namespace
{
    using namespace kai;
    using Access = RealSensePreviewTestAccess;

    void configure(w_RealSense &driver, const json &patch)
    {
        json errors;
        const bool ok = Access::config(driver, patch, errors);
        if (!ok)
        {
            std::cerr << errors.dump() << '\n';
        }
        assert(ok);
    }

    class MotionSource
    {
    public:
        explicit MotionSource(w_RealSense &driver)
            : m_sensor(m_device.add_sensor("OpenKAI motion test"))
        {
            rs2_motion_stream stream{};
            stream.type = RS2_STREAM_ACCEL;
            stream.uid = 1;
            stream.fps = 200;
            stream.fmt = RS2_FORMAT_MOTION_XYZ32F;
            m_acc = m_sensor.add_motion_stream(stream);
            stream.type = RS2_STREAM_GYRO;
            stream.uid = 2;
            m_gyro = m_sensor.add_motion_stream(stream);
            m_sensor.open(std::vector<rs2::stream_profile>{m_acc, m_gyro});
            m_sensor.start(
                [&driver](rs2::frame frame)
                {
                    Access::frame(driver, std::move(frame));
                });
        }

        ~MotionSource()
        {
            m_sensor.stop();
            m_sensor.close();
        }

        void sample()
        {
            send(m_acc, {0, 0, 9.80665f});
            send(m_gyro, {0, 0, 0.3f});
            m_timeMs += 5;
            ++m_number;
        }

    private:
        void send(const rs2::stream_profile &profile, rs2_vector value)
        {
            rs2_software_motion_frame frame{};
            frame.data = new rs2_vector(value);
            frame.deleter = [](void *data)
            {
                delete static_cast<rs2_vector *>(data);
            };
            frame.timestamp = m_timeMs;
            frame.domain = RS2_TIMESTAMP_DOMAIN_HARDWARE_CLOCK;
            frame.frame_number = m_number;
            frame.profile = profile.get();
            m_sensor.on_motion_frame(frame);
        }

        rs2::software_device m_device;
        rs2::software_sensor m_sensor;
        rs2::stream_profile m_acc;
        rs2::stream_profile m_gyro;
        double m_timeMs = 1000;
        int m_number = 1;
    };

    void run()
    {
        JsonCfg config;
        config.setJson({{"name", "realsense-preview-test"}, {"class", "w_RealSense"},
                        {"bRGB", false}, {"bDepth", false}, {"bIR", false}, {"bIMU", true},
                        {"bPCL", false}, {"bPCLRGB", false}, {"bAlign", false}});
        d_IMUStream imu;
        w_RealSense driver;
        driver.Base::setConfig(&config, config.getJson());
        assert(driver.loadConfig());
        Access::output(driver, imu);
        assert(Access::config(driver).at("bIMUPreview") == false);
        const auto schema = Access::schema(driver);
        const auto field = std::find_if(schema.begin(), schema.end(),
                                        [](const json &entry)
                                        {
                                            return entry.at("key") == "bIMUPreview";
                                        });
        assert(field != schema.end() && field->at("type") == "bool" &&
               field->at("restart") == false);
        json errors;
        assert(!Access::config(driver, {{"bIMUPreview", 1}}, errors));
        assert(errors.contains("bIMUPreview") && Access::config(driver).at("bIMUPreview") == false);

        // Mark the module open without a hardware pipeline. Preview-only edits
        // must succeed without trying to reopen a physical camera.
        Access::opened(driver, true);
        MotionSource source(driver);
        source.sample();
        source.sample();
        auto values = Access::values(driver);
        assert(values.at("enabled") == true && values.at("previewEnabled") == false);
        assert(values.at("available") == false && values.at("tGyro") == "0");
        assert(Access::retained(driver).m_tGyro == 0);

        configure(driver, {{"bIMUPreview", true}});
        assert(Access::values(driver).at("available") == false);
        source.sample();
        source.sample();
        values = Access::values(driver);
        assert(values.at("deviceOpen") == true && values.at("previewEnabled") == true);
        assert(values.at("available") == true && values.at("orientationValid") == true);
        const auto retained = Access::retained(driver);
        configure(driver, {{"bIMUPreview", false}});
        source.sample();
        source.sample();
        values = Access::values(driver);
        assert(values.at("available") == false && values.at("orientationValid") == false);
        assert(values.at("fusion") == false && values.at("tFusion") == "0");
        assert(Access::retained(driver).m_tGyro == retained.m_tGyro);
        assert(Access::retained(driver).m_tAcc == retained.m_tAcc);
        driver.close();
        assert(Access::retained(driver).m_tFusion == retained.m_tFusion); // No reset while off.

        configure(driver, {{"bIMUPreview", true}});
        assert(Access::retained(driver).m_tGyro == 0 && Access::retained(driver).m_tFusion == 0);
        Access::opened(driver, true);
        source.sample();
        assert(Access::values(driver).at("orientationValid") == false);
        source.sample();
        assert(Access::values(driver).at("orientationValid") == true);

        // SDK callbacks must not race preview toggles or wait for the device
        // mutex used by close()/pipeline.stop(). Raw samples are never gated.
        std::thread producer(
            [&source]
            {
                for (int i = 0; i < 100; ++i)
                {
                    source.sample();
                }
            });
        for (int i = 0; i < 100; ++i)
        {
            configure(driver, {{"bIMUPreview", i % 2 == 0}});
        }
        producer.join();
        std::deque<d_IMUStream::IMU_DATA> gyro;
        std::deque<d_IMUStream::IMU_DATA> acc;
        imu.get(gyro, acc);
        assert(gyro.size() == 108 && acc.size() == 108);
        assert(std::abs(acc.back().m_value.z() - 9.80665f) < 1e-5f);
        assert(std::abs(gyro.back().m_value.z() - 0.3f) < 1e-6f);

        configure(driver, {{"bIMUPreview", true}});
        assert(driver.saveConfig(false));
        assert(config.getJson()->at("bIMUPreview") == true);
        Access::opened(driver, false);
        w_RealSense restored;
        restored.Base::setConfig(&config, config.getJson());
        assert(restored.loadConfig() && Access::config(restored).at("bIMUPreview") == true);
        configure(restored, {{"bIMUPreview", false}});
        assert(restored.saveConfig(false) && config.getJson()->at("bIMUPreview") == false);
    }
}

int main()
{
    run();
    std::cout << "RealSense IMU preview switch tests passed\n";
}
#endif
