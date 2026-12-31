#include "../../src/Vision/RGBD/w_Scepter.h"
#include "../../src/Protocol/w_JSONBase.h"

#include <cassert>
#include <chrono>
#include <condition_variable>
#include <future>
#include <iostream>
#include <thread>

namespace kai
{
	struct ScepterColorTestAccess
	{
		static void attach(w_Scepter &driver, d_PCLFrame &cloud)
		{
			driver.m_scDevHandle = reinterpret_cast<ScDeviceHandle>(1);
			driver.m_bOpened = true;
			driver.m_pPCLout = &cloud;
			driver.m_bRGB = false;
			driver.m_bDepth = true;
			driver.m_bPCL = driver.m_bPCLRGB = driver.m_btRGB = true;
		}

		static bool capture(w_Scepter &driver)
		{
			return driver.updateScRGBD();
		}

		static bool openForWork(w_Scepter &driver)
		{
			auto lock = driver.lockScForWork();
			return driver.open();
		}

		static bool commandWaiting(w_Scepter &driver)
		{
			if (!driver.m_scAdmission.try_lock())
			{
				return true;
			}
			driver.m_scAdmission.unlock();
			return false;
		}

		static void publish(w_Scepter &driver)
		{
			driver.updatePCL();
		}

		static bool pending(w_Scepter &driver)
		{
			std::lock_guard<std::mutex> lock(driver.m_mutexPCL);
			return driver.m_bPCLFrame;
		}

		static uint64_t depthStamp(w_Scepter &driver)
		{
			std::lock_guard<std::mutex> lock(driver.m_mutexPCL);
			return driver.m_pclFrame.m_tStamp;
		}

		static void maxAge(w_Scepter &driver, int milliseconds)
		{
			driver.m_pclColorMaxAgeMs = milliseconds;
		}

		static void expireColor(w_Scepter &driver)
		{
			std::lock_guard<std::mutex> lock(driver.m_mutexPCL);
			driver.m_tColorPCL =
			    getTns() - static_cast<uint64_t>(driver.m_pclColorMaxAgeMs + 1) * kNsPerMs;
		}

		static void disableColor(w_Scepter &driver, bool alignment)
		{
			if (alignment)
			{
				driver.m_btRGB = false;
			}
			else
			{
				driver.m_bPCLRGB = false;
			}
		}

		static bool config(w_Scepter &driver, const json &patch, bool device, json &errors)
		{
			return driver.applyConfig(patch, device, errors);
		}

		static json values(w_Scepter &driver)
		{
			return driver.configValues();
		}
	};
}

namespace
{
	using namespace kai;
	using Access = ScepterColorTestAccess;

	// Each SDK capture reuses the same buffers, including captures with no new
	// depth. Tests deliberately overwrite them before the PCL worker runs.
	struct FakeSDK
	{
		void capture(bool depthReady, bool colorReady, uint16_t millimeters = 1000,
		             uint64_t depthTime = 1000, uint64_t colorTime = 1000,
		             ScPixelFormat format = SC_PIXEL_FORMAT_BGR_888, uint16_t colorWidth = 2)
		{
			m_status = SC_OK;
			m_ready = {};
			m_ready.depth = depthReady;
			m_ready.transformedColor = colorReady;
			m_depthPixels.assign(2, millimeters);
			m_colorPixels.resize(static_cast<size_t>(colorWidth) * 3);
			for (size_t i = 0; i < colorWidth; ++i)
			{
				m_colorPixels[i * 3] = 11;
				m_colorPixels[i * 3 + 1] = 73;
				m_colorPixels[i * 3 + 2] = 219;
			}
			m_depth = {1,
			           SC_DEPTH_FRAME,
			           SC_PIXEL_FORMAT_DEPTH_MM16,
			           reinterpret_cast<uint8_t *>(m_depthPixels.data()),
			           static_cast<uint32_t>(m_depthPixels.size() * 2),
			           2,
			           1,
			           depthTime};
			m_color = {1, SC_TRANSFORM_COLOR_IMG_TO_DEPTH_SENSOR_FRAME, format,
			    m_colorPixels.data(),
			           static_cast<uint32_t>(m_colorPixels.size()),
			           colorWidth,
			           1,
			           colorTime};
		}

		ScStatus m_status = SC_OK;
		ScFrameReady m_ready{};
		ScFrame m_depth{};
		ScFrame m_color{};
		std::vector<uint16_t> m_depthPixels;
		std::vector<uint8_t> m_colorPixels;
		unsigned m_conversions = 0;
	} sdk;

	struct BlockedCapture
	{
		std::mutex m_mutex;
		std::condition_variable m_condition;
		bool m_enabled = false;
		bool m_entered = false;
		bool m_released = false;
		bool m_blockFollowing = false;
		bool m_nextEntered = false;
		bool m_nextReleased = false;
	} blockedCapture;

	class w_ReplyTransport : public w_JSONBase
	{
	public:
		bool sendJson(const json &value) override
		{
			m_reply = value;
			return true;
		}

		json m_reply;
	};

	struct Fixture
	{
		Fixture()
		{
			sdk = {};
			Access::attach(m_driver, m_cloud);
		}

		std::vector<GEOMETRY_POINT> publish()
		{
			const uint64_t captureStamp = Access::depthStamp(m_driver);
			Access::publish(m_driver);
			std::vector<GEOMETRY_POINT> points;
			assert(captureStamp != 0 && m_cloud.get(points) == captureStamp);
			for (const auto &point : points)
			{
				assert(point.m_tStamp == captureStamp);
			}
			return points;
		}

		d_PCLFrame m_cloud;
		w_Scepter m_driver;
	};

	void expectCloud(const std::vector<GEOMETRY_POINT> &points, float depth, const Vector3f &color)
	{
		assert(points.size() == 2);
		for (const auto &point : points)
		{
			assert(std::abs(point.m_vP.z() - depth) < 1e-6f);
			assert(point.m_vC.isApprox(color));
			assert(point.m_tStamp != 0);
		}
	}

	const Vector3f bgrColor(219.f / 255, 73.f / 255, 11.f / 255);
	const Vector3f white(1, 1, 1);

	void independentStreamsAndOwnedBuffers()
	{
		Fixture fixture;
		sdk.capture(false, true);
		assert(Access::capture(fixture.m_driver));
		assert(!Access::pending(fixture.m_driver));
		std::fill(sdk.m_colorPixels.begin(), sdk.m_colorPixels.end(), 255);

		// A separate depth notification uses the retained owned aligned color.
		sdk.capture(true, false, 1200, 1100);
		assert(Access::capture(fixture.m_driver));
		std::fill(sdk.m_depthPixels.begin(), sdk.m_depthPixels.end(), 9000);
		expectCloud(fixture.publish(), 1.2f, bgrColor);
		const unsigned converted = sdk.m_conversions;
		const uint64_t published = fixture.m_cloud.getTstamp();
		Access::publish(fixture.m_driver);
		assert(sdk.m_conversions == converted && fixture.m_cloud.getTstamp() == published);

		// Color arriving after depth must not drop the pending depth frame.
		sdk.capture(true, false, 1700, 1200);
		assert(Access::capture(fixture.m_driver));
		sdk.capture(false, true, 8000, 0, 1250);
		assert(Access::capture(fixture.m_driver));
		expectCloud(fixture.publish(), 1.7f, bgrColor);
	}

	void timeoutAndLatestDepth()
	{
		Fixture fixture;
		sdk.capture(true, true, 1400);
		assert(Access::capture(fixture.m_driver));
		sdk.m_status = SC_GET_FRAME_READY_TIME_OUT;
		std::fill(sdk.m_depthPixels.begin(), sdk.m_depthPixels.end(), 8000);
		std::fill(sdk.m_colorPixels.begin(), sdk.m_colorPixels.end(), 255);
		assert(!Access::capture(fixture.m_driver));
		assert(Access::pending(fixture.m_driver));
		expectCloud(fixture.publish(), 1.4f, bgrColor);

		// The bounded pending slot retains the newest valid depth, not a backlog.
		sdk.capture(true, false, 1500, 1100);
		assert(Access::capture(fixture.m_driver));
		sdk.capture(true, false, 1900, 1200);
		assert(Access::capture(fixture.m_driver));
		expectCloud(fixture.publish(), 1.9f, bgrColor);

		// A malformed SDK frame cannot replace the last valid pending input.
		sdk.capture(true, true, 1800, 1300, 1300);
		assert(Access::capture(fixture.m_driver));
		sdk.capture(true, true, 5000, 1400, 1400);
		sdk.m_depth.dataLen = sdk.m_color.dataLen = 0;
		assert(Access::capture(fixture.m_driver));
		expectCloud(fixture.publish(), 1.8f, bgrColor);
	}

	void colorValidityAndFallback()
	{
		for (int scenario = 0; scenario < 6; ++scenario)
		{
			Fixture scenarioFixture;
			if (scenario == 5)
			{
				Access::disableColor(scenarioFixture.m_driver, true);
			}
			sdk.capture(true, scenario != 0, 1000,
				scenario == 2 ? 2501 : 1000,
			            scenario == 3 ? 2501 : 1000,
				SC_PIXEL_FORMAT_BGR_888, scenario == 4 ? 1 : 2);
			assert(Access::capture(scenarioFixture.m_driver));
			if (scenario == 1)
			{
				Access::expireColor(scenarioFixture.m_driver);
			}
			// Missing, old, future-skewed, mismatched, or disabled color must
			// never suppress current depth points used by obstacle avoidance.
			expectCloud(scenarioFixture.publish(), 1.f, white);
		}
		Fixture fixture;
		Access::disableColor(fixture.m_driver, false);
		sdk.capture(true, true);
		assert(Access::capture(fixture.m_driver));
		expectCloud(fixture.publish(), 1.f, white);
	}

	void publicationDuringNextCapture()
	{
		Fixture fixture;
		Access::maxAge(fixture.m_driver, 10000);
		sdk.capture(true, true, 1300);
		assert(Access::capture(fixture.m_driver));
		const uint64_t stamp = Access::depthStamp(fixture.m_driver);
		const unsigned conversions = sdk.m_conversions;

		// The next SDK wait owns the device mutex until explicitly released.
		// Publishing the previous frame must not depend on that mutex or make
		// another SDK call; otherwise a busy capture loop can starve the viewer.
		sdk.capture(false, false, 9000);
		{
			std::lock_guard<std::mutex> lock(blockedCapture.m_mutex);
			blockedCapture.m_enabled = true;
			blockedCapture.m_entered = blockedCapture.m_released = false;
		}
		auto capture = std::async(std::launch::async,
		                          [&fixture]
		                          {
			                          return Access::capture(fixture.m_driver);
		                          });
		bool entered;
		{
			std::unique_lock<std::mutex> lock(blockedCapture.m_mutex);
			entered = blockedCapture.m_condition.wait_for(lock, std::chrono::seconds(2),
			    []
			    {
				    return blockedCapture.m_entered;
			    });
		}
		auto publisher = std::async(std::launch::async,
		                            [&fixture]
		                            {
			                            Access::publish(fixture.m_driver);
		                            });
		const bool publishedWhileBlocked =
		    publisher.wait_for(std::chrono::seconds(1)) == std::future_status::ready;
		// Release and join before checking the result so regressions fail rather
		// than hanging while the future destructors wait for a blocked worker.
		{
			std::lock_guard<std::mutex> lock(blockedCapture.m_mutex);
			blockedCapture.m_released = true;
		}
		blockedCapture.m_condition.notify_all();
		const bool captured = capture.get();
		publisher.get();
		assert(entered && captured && publishedWhileBlocked);
		assert(sdk.m_conversions == conversions);
		std::vector<GEOMETRY_POINT> points;
		assert(fixture.m_cloud.get(points) == stamp);
		for (const auto &point : points)
		{
			assert(point.m_tStamp == stamp);
		}
		expectCloud(points, 1.3f, bgrColor);
	}

	void commandAdmissionBetweenCaptures()
	{
		Fixture fixture;
		fixture.m_driver.setName("scepter");
		w_ReplyTransport transport;
		sdk.capture(false, false);
		{
			std::lock_guard<std::mutex> lock(blockedCapture.m_mutex);
			blockedCapture.m_enabled = blockedCapture.m_blockFollowing = true;
			blockedCapture.m_entered = blockedCapture.m_released = false;
			blockedCapture.m_nextEntered = blockedCapture.m_nextReleased = false;
		}
		auto captures = std::async(std::launch::async,
		                           [&fixture]
		                           {
			                           const bool first = Access::capture(fixture.m_driver);
			                           const bool opened = Access::openForWork(fixture.m_driver);
			                           return Access::capture(fixture.m_driver) && first && opened;
		                           });
		bool entered;
		{
			std::unique_lock<std::mutex> lock(blockedCapture.m_mutex);
			entered = blockedCapture.m_condition.wait_for(lock, std::chrono::seconds(2),
			    []
			    {
				    return blockedCapture.m_entered;
			    });
		}
		auto command = std::async(std::launch::async,
		    [&fixture, &transport]
		    {
			    fixture.m_driver.jsonCmd({{"module", "scepter"}, {"cmd", "getConfig"},
			                                              {"requestId", "camera-admission-test"}},
			        &transport);
		    });

		// A waiting command holds admission while the first capture owns the
		// SDK. Wait for that state before releasing capture, without relying on
		// scheduler timing or sleeping inside the production capture loop.
		bool queued = false;
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
		while (!(queued = Access::commandWaiting(fixture.m_driver)) &&
		       std::chrono::steady_clock::now() < deadline)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		{
			std::lock_guard<std::mutex> lock(blockedCapture.m_mutex);
			blockedCapture.m_released = true;
		}
		blockedCapture.m_condition.notify_all();
		bool nextEntered;
		{
			std::unique_lock<std::mutex> lock(blockedCapture.m_mutex);
			nextEntered = blockedCapture.m_condition.wait_for(lock, std::chrono::seconds(2),
			    []
			    {
				    return blockedCapture.m_nextEntered;
			    });
		}
		// The command must have acquired the device between captures, so its
		// reply can finish even while the next SDK wait remains blocked.
		const bool repliedWhileBlocked =
		    command.wait_for(std::chrono::seconds(1)) == std::future_status::ready;
		{
			std::lock_guard<std::mutex> lock(blockedCapture.m_mutex);
			blockedCapture.m_nextReleased = true;
		}
		blockedCapture.m_condition.notify_all();
		const bool captured = captures.get();
		command.get();
		assert(entered && queued && nextEntered && captured && repliedWhileBlocked);
		assert(transport.m_reply.at("requestId") == "camera-admission-test");
		assert(transport.m_reply.at("module") == "scepter" &&
		       transport.m_reply.at("cmd") == "getConfig");
		assert(transport.m_reply.at("bSuccess") == true &&
		       transport.m_reply.at("deviceOpen") == true);
		assert(!transport.m_reply.at("schema").empty());
		assert(transport.m_reply.at("config").at("bPCLRGB") == true);
	}

	void pixelOrderAndZeroDeviceTimestamps()
	{
		for (auto format : {SC_PIXEL_FORMAT_BGR_888, SC_PIXEL_FORMAT_BGR_888_JPEG,
		                    SC_PIXEL_FORMAT_RGB_888, SC_PIXEL_FORMAT_RGB_888_JPEG})
		{
			Fixture fixture;
			sdk.capture(false, true, 1000, 0, 0, format);
			assert(Access::capture(fixture.m_driver));
			sdk.capture(true, false, 1000, 0, 0);
			assert(Access::capture(fixture.m_driver));
			const bool rgb =
			    format == SC_PIXEL_FORMAT_RGB_888 || format == SC_PIXEL_FORMAT_RGB_888_JPEG;
			expectCloud(fixture.publish(), 1.f,
			            rgb ? Vector3f(11.f / 255, 73.f / 255, 219.f / 255) : bgrColor);
		}
	}

	void sameCaptureOnly()
	{
		Fixture fixture;
		Access::maxAge(fixture.m_driver, 0);
		sdk.capture(true, true);
		assert(Access::capture(fixture.m_driver));
		expectCloud(fixture.publish(), 1.f, bgrColor);
		sdk.capture(true, false, 1200, 1100);
		assert(Access::capture(fixture.m_driver));
		expectCloud(fixture.publish(), 1.2f, white);
	}

	void resetRetainedFrames()
	{
		for (bool close : {false, true})
		{
			Fixture fixture;
			sdk.capture(true, true);
			assert(Access::capture(fixture.m_driver));
			if (close)
			{
				fixture.m_driver.close();
				Access::attach(fixture.m_driver, fixture.m_cloud);
			}
			else
			{
				json errors;
				assert(Access::config(fixture.m_driver, {{"pclColorMaxAgeMs", 500}}, true, errors));
			}
			assert(!Access::pending(fixture.m_driver));
			Access::publish(fixture.m_driver);
			assert(fixture.m_cloud.getTstamp() == 0);
			sdk.capture(true, false);
			assert(Access::capture(fixture.m_driver));
			expectCloud(fixture.publish(), 1.f, white);
		}
	}

	void configuration()
	{
		JsonCfg cfg;
		cfg.setJson({{"camera", {{"class", "w_Scepter"}, {"thread", {{"fps", 10}}},
		               {"threadPP", {{"fps", 10}}}, {"pclColorMaxAgeMs", 275}}}});
		json &settings = (*cfg.getJson())["camera"];
		w_Scepter driver;
		driver.setName("camera");
		driver.setConfig(&cfg, &settings);
		assert(driver.loadConfig());
		assert(Access::values(driver).at("pclColorMaxAgeMs") == 275);
		assert(driver.saveConfig(false));
		assert(settings.at("pclColorMaxAgeMs") == 275);
		json errors;
		for (const json &invalid :
		     {json(-1), json(10001), json(0.5), json("1000"),
		                            json(static_cast<uint64_t>(INT_MAX) + 1)})
		{
			assert(!Access::config(driver, {{"pclColorMaxAgeMs", invalid}}, false, errors));
			assert(errors.contains("pclColorMaxAgeMs"));
			assert(Access::values(driver).at("pclColorMaxAgeMs") == 275);
		}
		assert(Access::config(driver, {{"pclColorMaxAgeMs", 10000}}, false, errors));
		assert(Access::values(driver).at("pclColorMaxAgeMs") == 10000);
		assert(Access::config(driver, {{"pclColorMaxAgeMs", 0}}, false, errors));
		assert(driver.saveConfig(false));
		assert(settings.at("pclColorMaxAgeMs") == 0);
		assert(driver.loadConfig());
		assert(Access::values(driver).at("pclColorMaxAgeMs") == 0);
		settings["pclColorMaxAgeMs"] = -1;
		assert(!driver.loadConfig());
		w_Scepter defaults;
		assert(Access::values(defaults).at("pclColorMaxAgeMs") == 1000);
	}
}

extern "C" ScStatus __wrap_scGetFrameReady(ScDeviceHandle device, uint16_t, ScFrameReady *ready)
{
	assert(device == reinterpret_cast<ScDeviceHandle>(1));
	{
		std::unique_lock<std::mutex> lock(blockedCapture.m_mutex);
		if (blockedCapture.m_enabled)
		{
			blockedCapture.m_entered = true;
			blockedCapture.m_condition.notify_all();
			blockedCapture.m_condition.wait(lock,
			                                []
			                                {
				                                return blockedCapture.m_released;
			                                });
			blockedCapture.m_enabled = false;
		}
		else if (blockedCapture.m_blockFollowing)
		{
			blockedCapture.m_nextEntered = true;
			blockedCapture.m_condition.notify_all();
			blockedCapture.m_condition.wait(lock,
			                                []
			                                {
				                                return blockedCapture.m_nextReleased;
			                                });
			blockedCapture.m_blockFollowing = false;
		}
	}
	*ready = sdk.m_ready;
	return sdk.m_status;
}

extern "C" ScStatus __wrap_scGetFrame(ScDeviceHandle, ScFrameType type, ScFrame *frame)
{
	if (type == SC_DEPTH_FRAME && sdk.m_ready.depth)
	{
		*frame = sdk.m_depth;
	}
	else if (type == SC_TRANSFORM_COLOR_IMG_TO_DEPTH_SENSOR_FRAME && sdk.m_ready.transformedColor)
	{
		*frame = sdk.m_color;
	}
	else
	{
		assert(false && "Unexpected SDK frame request");
		return SC_INVALID_FRAME_TYPE;
	}
	return SC_OK;
}

extern "C" ScStatus __wrap_scConvertDepthFrameToPointCloudVector(
	ScDeviceHandle, const ScFrame *frame, ScVector3f *points)
{
	++sdk.m_conversions;
	assert(frame->pixelFormat == SC_PIXEL_FORMAT_DEPTH_MM16);
	assert(frame->dataLen >= static_cast<size_t>(frame->width) * frame->height * sizeof(uint16_t));
	const auto *depth = reinterpret_cast<const uint16_t *>(frame->pFrameData);
	for (size_t i = 0; i < static_cast<size_t>(frame->width) * frame->height; ++i)
	{
		points[i] = {static_cast<float>(i), 0, static_cast<float>(depth[i])};
	}
	return SC_OK;
}

extern "C" ScStatus __wrap_scStopStream(ScDeviceHandle)
{
	return SC_OK;
}

extern "C" ScStatus __wrap_scCloseDevice(ScDeviceHandle *device)
{
	*device = nullptr;
	return SC_OK;
}

int main()
{
	independentStreamsAndOwnedBuffers();
	timeoutAndLatestDepth();
	publicationDuringNextCapture();
	commandAdmissionBetweenCaptures();
	colorValidityAndFallback();
	pixelOrderAndZeroDeviceTimestamps();
	sameCaptureOnly();
	resetRetainedFrames();
	configuration();
	std::cout
	    << "Scepter asynchronous color, nonblocking publication, command admission, owned frames, fallback, reset and configuration tests passed\n";
}
