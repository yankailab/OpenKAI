#include "w_WebGeometry.h"
#include "WebAssets.h"
#include "../../w_Console.h"
#include "../../../Instance/InstanceMgr.h"
#include "../../../IO/WebSocketStream.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <set>

namespace kai
{
	w_WebGeometry::w_WebGeometry() : m_http(new HttpServer)
	{
		m_streams[0].m_type = webselectableoctgrid::Type::Points;
		m_streams[1].m_type = webselectableoctgrid::Type::Lines;
	}

	w_WebGeometry::~w_WebGeometry()
	{
		stop();
	}

	bool w_WebGeometry::loadConfig(void)
	{
		IF_F(!w_GeometryViewerBase::loadConfig());
		const json &config = *m_pJ;
		jKv(config, "host", m_host);
		jKv(config, "port", m_port);
		jKv(config, "webRoot", m_root);
		jKv(config, "nClientMax", m_maxClients);
		jKv(config, "bAutoBound", m_autoBound);
		jKv(config, "bShowGrid", m_showGrid);
		jKv<float>(config, "vBgCol", m_background);
		IF_Le_F(m_port < 1 || m_port > 65535 || m_maxClients < 1 || m_maxClients > 64,
		        "Invalid viewer port/client limit");
		IF_Le_F(m_nPbuf < 0 || m_nLbuf < 0, "Invalid geometry buffer limits");
		// Resolve relative to launch directory, then the executable's copied assets.
		if (!std::filesystem::is_directory(m_root) && !config.contains("webRoot"))
		{
			std::error_code ec;
			auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
			if (!ec)
			{
				m_root = (exe.parent_path() / "html/viewer/w_GeometryBase").string();
			}
		}
		IF_Le_F(!std::filesystem::is_regular_file(
		            std::filesystem::path(m_root) / "vendor/three.module.min.js"),
		    "Viewer assets not found in webRoot: " + m_root);
		return true;
	}

	bool w_WebGeometry::saveConfig(bool bExport)
	{
		IF_F(!w_GeometryViewerBase::saveConfig(false));

		json &config = *m_pJ;
		config["host"] = m_host;
		config["port"] = m_port;
		config["webRoot"] = m_root;
		config["nClientMax"] = m_maxClients;
		config["bAutoBound"] = m_autoBound;
		config["bShowGrid"] = m_showGrid;
		config["vBgCol"] = {m_background.x(), m_background.y(), m_background.z(), m_background.w()};

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_WebGeometry::link(InstanceMgr *pM)
	{
		IF_F(!w_GeometryViewerBase::link(pM));
		const json &config = *m_pJ;
		IF_Le_F(config.contains("vSelectableOctGrid") || config.contains("nCbuf"),
		        "WebGeometry supports only vGeometry points and lines");
		string error;
		IF_Le_F(!m_sources.link(config, pM, m_nPbuf, m_nLbuf, 0, error), error);
		IF_Le_F(m_sources.m_vGeometry.size() > 1024, "Viewer source limit is 1024");
		for (const auto &stream : m_streams)
		{
			uint64_t bytes = webselectableoctgrid::kHeaderBytes;
			for (const auto &source : m_sources.m_vGeometry)
			{
				if (includes(source, stream.m_type))
				{
					bytes += webselectableoctgrid::kObjectBytes +
					         webselectableoctgrid::vertexBytes(
					             stream.m_type == webselectableoctgrid::Type::Points
					                 ? static_cast<size_t>(source.m_nP)
					                 : static_cast<size_t>(source.m_nL) * 2);
				}
			}
			IF_Le_F(bytes > webselectableoctgrid::kMaxFrameBytes,
			        string(webselectableoctgrid::name(stream.m_type)) +
			            " stream exceeds 256 MiB; reduce its caps");
		}
		return true;
	}

	bool w_WebGeometry::start()
	{
		IF_F(m_running || !m_pT);
		// Recreate the stopped context only after releasing its transport references.
		for (auto &stream : m_streams)
		{
			stream.m_transport.reset();
		}
		m_http = std::make_unique<HttpServer>();
		for (auto &stream : m_streams)
		{
			stream.m_geometry.clear();
			stream.m_bPublished = false;
			stream.m_transport.reset(
			    new WebSocketStream(m_http->context(), hello(stream.m_type), m_maxClients));
		}
		m_paused = false;
		m_running = true;
		m_pT->run();
		try
		{
			// An owned/joined worker avoids w_Thread's asynchronous cancellation during teardown.
			m_worker = std::thread(
			    [this]
			    {
				    update();
			    });
		}
		catch (const std::exception &cause)
		{
			stop();
			LOG_E(cause.what());
			return false;
		}
		return true;
	}

	void w_WebGeometry::stop()
	{
		{
			std::lock_guard<std::mutex> lock(m_waitMutex);
			m_running = false;
		}
		m_wakeup.notify_all();
		if (m_worker.joinable())
		{
			m_worker.join();
		}
		m_http->stop();
		for (auto &stream : m_streams)
		{
			if (stream.m_transport)
			{
				stream.m_transport->stop();
			}
		}
		if (m_pT)
		{
			m_pT->stop();
		}
	}

	void w_WebGeometry::pause()
	{
		m_paused = true;
	}

	void w_WebGeometry::resume()
	{
		m_paused = false;
	}

	void w_WebGeometry::console(void *console)
	{
		w_GeometryViewerBase::console(console);
		if (console)
		{
			for (const auto &stream : m_streams)
			{
				static_cast<w_Console *>(console)->addMsg(
				    string(webselectableoctgrid::name(stream.m_type)) + " clients: " +
				    std::to_string(stream.m_transport ? stream.m_transport->nClient() : 0) +
				    ", frame bytes: " + std::to_string(stream.m_bytes.load()));
			}
		}
	}

	void w_WebGeometry::updateAllGeometries()
	{
		for (auto &stream : m_streams)
		{
			if (stream.m_transport->nClient())
			{
				try
				{
					publish(stream);
				}
				catch (const std::exception &cause)
				{
					LOG_E(string(webselectableoctgrid::name(stream.m_type)) +
					      " stream: " + cause.what());
				}
			}
		}
	}

	void w_WebGeometry::update()
	{
		std::vector<std::pair<std::string, WebSocketStream *>> routes;
		for (auto &stream : m_streams)
		{
			routes.emplace_back(string("/stream/") + webselectableoctgrid::name(stream.m_type),
			                    stream.m_transport.get());
		}
		bool listening = false;
		while (m_running)
		{
			if (!listening)
			{
				std::string error;
				listening =
				    m_http->start(m_host, static_cast<uint16_t>(m_port), m_root,
				                          WebSocketStream::routes(routes),
				                  &error,
					32, webviewer::commonAssets(m_root));
				if (!listening)
				{
					LOG_E("HTTP initialization failed; retrying: " + error);
					std::unique_lock<std::mutex> lock(m_waitMutex);
					m_wakeup.wait_for(lock, std::chrono::seconds(1),
					                  [this]
					                  {
						                  return !m_running;
					                  });
					continue;
				}
				LOG_I("WebGeometry: http://" + m_host + ":" + i2str(m_port) + "/");
			}
			const auto deadline = std::chrono::steady_clock::now() +
			    std::chrono::microseconds(static_cast<int64_t>(1000000 / m_pT->getTargetFPS()));
			if (!m_paused)
			{
				updateAllGeometries();
			}
			std::unique_lock<std::mutex> lock(m_waitMutex);
			m_wakeup.wait_until(lock, deadline,
			                    [this]
			                    {
				                    return !m_running;
			                    });
		}
	}

	bool w_WebGeometry::includes(const VIEWER_GEOMETRY_SOURCE &source,
	                             webselectableoctgrid::Type type) const
	{
		return source.m_bVisible &&
		       (type == webselectableoctgrid::Type::Points ? source.m_nP > 0 : source.m_nL > 0);
	}

	void w_WebGeometry::publish(Stream &stream)
	{
		const uint64_t now = getTns();
		const uint64_t expiry = m_dTexpire && now > m_dTexpire ? now - m_dTexpire : 0;
		bool changed = !stream.m_bPublished;
		stream.m_geometry.resize(m_sources.m_vGeometry.size());
		for (size_t i = 0; i < m_sources.m_vGeometry.size(); ++i)
		{
			const auto &source = m_sources.m_vGeometry[i];
			if (includes(source, stream.m_type))
			{
				changed =
				    stream.m_geometry[i].refresh(source, stream.m_type,
				                                       static_cast<uint32_t>(i), expiry) ||
				    changed;
			}
		}
		if (!changed)
		{
			return;
		}

		std::shared_ptr<std::vector<uint8_t>> frame;
		for (auto &buffer : stream.m_buffers)
		{
			if (buffer.use_count() == 1)
			{
				frame = buffer;
				break;
			}
		}
		if (!frame)
		{
			frame = std::make_shared<std::vector<uint8_t>>();
			stream.m_buffers.push_back(frame);
		}
		webselectableoctgrid::begin(*frame, stream.m_type, ++stream.m_sequence, now);
		uint32_t count = 0;

		for (size_t i = 0; i < m_sources.m_vGeometry.size(); ++i)
		{
			if (!includes(m_sources.m_vGeometry[i], stream.m_type))
			{
				continue;
			}
			stream.m_geometry[i].appendTo(*frame);
			++count;
		}
		webselectableoctgrid::finish(*frame, count);
		stream.m_bytes = frame->size();
		stream.m_transport->publish(frame);
		stream.m_bPublished = true;
	}

	std::string w_WebGeometry::hello(webselectableoctgrid::Type type) const
	{
		json message;
		message["type"] = "hello";
		message["version"] = webselectableoctgrid::kVersion;
		message["stream"] = webselectableoctgrid::name(type);
		message["autoBound"] = m_autoBound;
		message["showGrid"] = m_showGrid;
		message["background"] = {m_background.x(), m_background.y(), m_background.z()};
		message["camera"] = {
		    {"eye", {m_camPose.m_vEye.x(), m_camPose.m_vEye.y(), m_camPose.m_vEye.z()}},
		    {"target", {m_camPose.m_vLookAt.x(), m_camPose.m_vLookAt.y(), m_camPose.m_vLookAt.z()}},
		    {"up", {m_camPose.m_vUp.x(), m_camPose.m_vUp.y(), m_camPose.m_vUp.z()}},
		    {"type", m_camProj.m_type},
		    {"fov", m_camProj.m_fov},
		    {"near", std::max(0.001f, m_camProj.m_vNF.x())},
		    {"far", m_camProj.m_vNF.y() == FLT_MAX ? 1000000.f : m_camProj.m_vNF.y()},
		    {"lr", {m_camProj.m_vLR.x(), m_camProj.m_vLR.y()}},
		    {"bt", {m_camProj.m_vBT.x(), m_camProj.m_vBT.y()}}};
		message["objects"] = json::array();
		uint32_t id = 0;
		for (const auto &source : m_sources.m_vGeometry)
		{
			message["objects"].push_back(
			    {{"id", id++}, {"name", source.m_name}, {"selectableGrid", false}});
		}
		return message.dump();
	}
}
