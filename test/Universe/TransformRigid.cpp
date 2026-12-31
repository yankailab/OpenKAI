#include "../../src/Universe/w_TransformRigid.h"
#include "../../src/Universe/Geometry/PointCloud/Pipeline/w_PCMerge.h"
#include "../../src/Universe/Geometry/PointCloud/w_PCLFile.h"
#ifdef WITH_PROTOCOL
#include "../../src/Protocol/w_JSONBase.h"
#endif
#ifdef WITH_SENSOR
#include "../../src/Sensor/LiDAR/Livox/Livox1/w_Livox1.h"
#include "../../src/Sensor/LiDAR/Livox/Livox2/w_Livox2.h"
#include "../../src/Sensor/LiDAR/RoboSense/Airy/w_Airy.h"
#include "../../src/Sensor/LiDAR/RoboSense/E1R/w_E1R.h"
#endif
#ifdef WITH_SLAM
#include "../../src/SLAM/w_SLAMBase.h"
#endif
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <thread>
#include <unistd.h>

#if defined(WITH_VISION) && defined(USE_OPENCV)
void testRGBDTransform(void);
#endif

#ifdef WITH_SENSOR
namespace kai
{
	struct Livox1TestAccess
	{
		static void transform(w_Livox1 &driver, w_TransformRigid *value)
		{
			driver.m_pTf = value;
		}
	};
}
#endif

namespace
{
	using namespace kai;

	class w_TransformHarness : public w_TransformRigid
	{
	public:
		bool parent(w_TransformHarness &parent)
		{
			m_pTfParent = &parent;
			parent.m_vpTf.push_back(this);
			return true;
		}

		void catchUp(void) override
		{
			++m_wakeups;
			w_ModuleBase::catchUp();
		}

		Isometry3d cachedPose(void)
		{
			std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
			return m_mPoseCombined;
		}

		std::atomic<unsigned> m_wakeups{0};
	};

	class w_MergeHarness : public w_PCMerge
	{
	public:
		~w_MergeHarness() override
		{
			join();
		}

		void join(void)
		{
			if (m_pT)
			{
				m_pT->join();
			}
		}
	};

	template <typename Consumer>
	class w_SaveHarness : public Consumer
	{
	public:
		void transform(w_TransformRigid *value)
		{
			this->m_pTf = value;
		}
	};

#ifdef WITH_SENSOR
	template <>
	class w_SaveHarness<w_Livox1> : public w_Livox1
	{
	public:
		void transform(w_TransformRigid *value)
		{
			Livox1TestAccess::transform(*this, value);
		}
	};
#endif

	json readConfig(const string &path)
	{
		JsonCfg cfg;
		assert(cfg.readFromFile(path));
		return *cfg.getJson();
	}

	void assertSavedPose(const json &config, const Vector3d &translation,
	                     const Quaterniond &rotation)
	{
		assert(config.at("vT") == json({translation.x(), translation.y(), translation.z()}));
		const auto &quaternion = config.at("vR");
		assert(quaternion.size() == 4);
		const Quaterniond saved(quaternion[3].get<double>(), quaternion[0].get<double>(),
		                        quaternion[1].get<double>(),
		                        quaternion[2].get<double>());
		assert(std::abs(saved.norm() - 1.0) < 1e-12);
		assert(saved.coeffs().isApprox(rotation.coeffs(), 1e-12));
	}

	template <typename Consumer>
	void testConsumerConfigIsolation(const string &className, json ownedFields,
	                                 const json &reloadFields = json::object())
	{
		char directory[] = "/tmp/openkai-transform-save-XXXXXX";
		assert(mkdtemp(directory));
		const string consumerPath = string(directory) + "/consumer.json";
		const string transformPath = string(directory) + "/transform.json";
		JsonCfg consumerCfg;
		JsonCfg transformCfg;
		json settings = ownedFields;
		settings["class"] = className;
		settings["w_TransformRigid"] = "mount";
		consumerCfg.setJson({{"consumer", settings}, {"unrelated", "preserve consumer document"}});
		transformCfg.setJson({{"mount", {{"class", "w_TransformRigid"}, {"vT", {0, 0, 0}},
			{"vR", {0, 0, 0.5, 0.5}}}}, {"unrelated", "preserve transform document"}});
		assert(consumerCfg.saveToFile(consumerPath));
		assert(transformCfg.saveToFile(transformPath));
		// readFromFile binds the filename used by saveConfig(true).
		assert(consumerCfg.readFromFile(consumerPath));
		assert(transformCfg.readFromFile(transformPath));
		const json consumerOnDisk = readConfig(consumerPath);
		const json transformOnDisk = readConfig(transformPath);
		json &consumerJson = (*consumerCfg.getJson())["consumer"];
		json &transformJson = (*transformCfg.getJson())["mount"];
		w_TransformHarness parent;
		w_TransformHarness transform;
		parent.setTranslation(100, 0, 0);
		parent.setRotation(0.5, 0, 0, 0.5);
		transform.setName("mount");
		transform.setConfig(&transformCfg, &transformJson);
		assert(transform.loadConfig());
		transform.parent(parent);
		transform.setTranslation(1, 2, 3);
		transform.setRotation(0, 0, 0.5, 0.5);
		const Quaterniond rotation = Quaterniond(0.5, 0, 0, 0.5).normalized();
		const json transformInMemory = *transformCfg.getJson();
		const Isometry3d originalPose = transform.getPose();
		const Isometry3d originalCombined = transform.getPoseCombined();
		assert(!originalCombined.matrix().isApprox(originalPose.matrix()));
		const auto assertTransformUnchanged =
		    [&transform, &transformCfg, &transformInMemory, &transformPath, &transformOnDisk]
		        (const Isometry3d &pose, const Isometry3d &combined)
		{
			assert(transform.getPose().matrix().isApprox(pose.matrix()));
			assert(transform.getPoseCombined().matrix().isApprox(combined.matrix()));
			assert(*transformCfg.getJson() == transformInMemory);
			assert(readConfig(transformPath) == transformOnDisk);
		};
		w_SaveHarness<Consumer> consumer;
		consumer.setName("consumer");
		consumer.Base::setConfig(&consumerCfg, &consumerJson);
		consumer.transform(&transform);
		assert(consumer.loadConfig());
		assertTransformUnchanged(originalPose, originalCombined);
		if (!reloadFields.empty())
		{
			consumerJson.update(reloadFields);
			ownedFields.update(reloadFields);
			assert(consumer.loadConfig());
			assertTransformUnchanged(originalPose, originalCombined);
		}
		// Only the consumer's own settings are restored in memory or exported.
		for (const auto &field : ownedFields.items())
		{
			consumerJson.erase(field.key());
		}
		assert(consumer.saveConfig(false));
		assertTransformUnchanged(originalPose, originalCombined);
		for (const auto &field : ownedFields.items())
		{
			assert(consumerJson.at(field.key()) == field.value());
		}
		assert(!consumerJson.contains("vT") && !consumerJson.contains("vR"));
		assert(readConfig(consumerPath) == consumerOnDisk);

		// An unsaved pose change must remain local to its owner when a consumer exports.
		transform.setTranslation(4, 5, 6);
		const Isometry3d changedPose = transform.getPose();
		const Isometry3d changedCombined = transform.getPoseCombined();
		assert(consumer.saveConfig(true));
		assertTransformUnchanged(changedPose, changedCombined);
		assert(readConfig(consumerPath) == *consumerCfg.getJson());
		assert((*consumerCfg.getJson())["unrelated"] == consumerOnDisk.at("unrelated"));
		assert(!consumerJson.contains("vT") && !consumerJson.contains("vR"));

		// The transform can still save its own normalized local pose independently.
		const json savedConsumer = *consumerCfg.getJson();
		assert(transform.saveConfig(false));
		assertSavedPose(transformJson, Vector3d(4, 5, 6), rotation);
		assert(readConfig(transformPath) == transformOnDisk);
		assert(transform.saveConfig(true));
		const json savedTransform = *transformCfg.getJson();
		assert(readConfig(transformPath) == savedTransform);
		assert(savedTransform.at("unrelated") == transformOnDisk.at("unrelated"));
		assert(*consumerCfg.getJson() == savedConsumer);
		assert(readConfig(consumerPath) == savedConsumer);

		consumer.transform(nullptr);
		consumerJson.erase("w_TransformRigid");
		consumer.setName("withoutTransform");
		transform.setTranslation(7, 8, 9);
		assert(consumer.saveConfig(false));
		assert(consumer.saveConfig(true));
		assert(readConfig(consumerPath) == *consumerCfg.getJson());
		assert(consumerJson.at("name") == "withoutTransform");
		assert(!consumerJson.contains("vT") && !consumerJson.contains("vR"));
		assert(*transformCfg.getJson() == savedTransform);
		assert(readConfig(transformPath) == savedTransform);
		assert(std::remove(consumerPath.c_str()) == 0);
		assert(std::remove(transformPath.c_str()) == 0);
		assert(rmdir(directory) == 0);
	}

	void testPose(void)
	{
		w_TransformRigid transform;
		assert(transform.getPoseCombined().matrix().isIdentity());
		assert(transform.getPoseCombinedf().matrix().isIdentity());
		transform.setTranslation(1.0, 2.0, 3.0);
		transform.setAngles(0.2, -0.3, 0.4);
		const Quaterniond expected = Eigen::AngleAxisd(0.4, Vector3d::UnitZ()) *
		                             Eigen::AngleAxisd(-0.3, Vector3d::UnitY()) *
		                             Eigen::AngleAxisd(0.2, Vector3d::UnitX());
		assert(transform.getPose().linear().isApprox(expected.toRotationMatrix()));
		assert(transform.getPose().translation().isApprox(Vector3d(1, 2, 3)));
		transform.setRotation(expected.x() * 2, expected.y() * 2, expected.z() * 2,
		                      expected.w() * 2, true);
		assert(transform.getAngles().isApprox(Vector3d(0.2, -0.3, 0.4)));
		assert(transform.getPoseCombinedf().matrix().isApprox(
		    transform.getPose().matrix().cast<float>()));
		const Isometry3d before = transform.getPose();
		transform.setRotation(0, 0, 0, 0);
		transform.setTranslation(std::numeric_limits<double>::quiet_NaN(), 0, 0);
		assert(transform.getPose().matrix().isApprox(before.matrix()));
	}

#ifdef WITH_PROTOCOL
	class w_TransformReplyTransport : public w_JSONBase
	{
	public:
		bool sendJson(const json &reply) override
		{
			m_replies.push_back(reply);
			return true;
		}

		vector<json> m_replies;
	};

	static json command(w_TransformReplyTransport &transport, Base &module, const string &cmd,
	                    const json &config = json())
	{
		const size_t before = transport.m_replies.size();
		module.jsonCmd({{"cmd", cmd},
		                {"module", "mount"},
		                {"requestId", "transform-test"},
		                {"config", config}},
		               &transport);
		assert(transport.m_replies.size() == before + 1);
		const json &reply = transport.m_replies.back();
		assert(reply.at("cmd") == cmd && reply.at("module") == "mount");
		assert(reply.at("requestId") == "transform-test");
		return reply;
	}

	void testJSONCmd(void)
	{
		char path[] = "/tmp/openkai-transform-jsoncmd-XXXXXX";
		const int fd = mkstemp(path);
		assert(fd >= 0);
		close(fd);
		JsonCfg cfg;
		cfg.setJson(
		    {{"mount", {{"class", "w_TransformRigid"}, {"vT", {0, 0, 0}}, {"vR", {0, 0, 0, 1}}}},
		     {"unrelated", "preserve"}});
		assert(cfg.saveToFile(path));
		assert(cfg.readFromFile(path));
		w_TransformRigid transform;
		transform.setName("mount");
		transform.setConfig(&cfg, &(*cfg.getJson())["mount"]);
		assert(transform.loadConfig());
		w_TransformReplyTransport transport;
		// Exercise the same virtual dispatch used by w_JSONCmd.
		Base &module = transform;
		json reply = command(transport, module, "getConfig");
		assert(reply.at("bSuccess") == true);
		assert(reply.at("config").at("vT") == json({0, 0, 0}));
		assert(reply.at("config").at("vAngle") == json({0, 0, 0}));
		reply = command(transport, module, "setConfig",
		                {{"vT", {"1.5", 2, -3}}, {"vAngle", {0.2, "-0.3", 0.4}}});
		assert(reply.at("bSuccess") == true);
		assert(transform.getTranslation().isApprox(Vector3d(1.5, 2, -3)));
		assert(transform.getAngles().isApprox(Vector3d(0.2, -0.3, 0.4)));
		assert(transform.getPoseCombinedf().matrix().isApprox(
		    transform.getPose().matrix().cast<float>()));
		assert(readConfig(path).at("mount").at("vT") == json({0, 0, 0}));
		// A translation-only edit must preserve a rotation supplied directly as a quaternion.
		transform.setRotation(0, 0, 0.5, 0.5);
		const Quaterniond directRotation = transform.getRotation();
		reply = command(transport, module, "setConfig", {{"vT", {1.5, 2, -3}}});
		assert(reply.at("bSuccess") == true);
		assert(transform.getRotation().coeffs().isApprox(directRotation.coeffs()));
		assert(std::abs(reply.at("config").at("vAngle")[2].get<double>() - std::acos(-1.0) / 2) <
		       1e-12);
		assert(command(transport, module, "setConfig", {{"vAngle", {0.2, -0.3, 0.4}}})
		           .at("bSuccess") == true);
		const Isometry3d applied = transform.getPose();
		const vector<json> invalid = {json(), json::array(),
		                              {{"vT", {4, 5, 6}}, {"vAngle", {0, "nan", 0}}},
		                              {{"vT", {4, 5, 6}}, {"vAngle", {0, 1}}},
		                              {{"vT", {4, 5, "6junk"}}}, {{"vT", {4, false, 6}}},
		                              {{"vT", {4, "1e9999", 6}}}, {{"vT", {4, "inf", 6}}},
		                              {{"vT", {4, 5, 6}}, {"unknown", 7}}};
		for (const json &config : invalid)
		{
			reply = command(transport, module, "setConfig", config);
			assert(reply.at("bSuccess") == false && reply.contains("error"));
			assert(transform.getPose().matrix().isApprox(applied.matrix()));
			assert(reply.at("config").at("vT") == json({1.5, 2, -3}));
		}
		reply = command(transport, module, "setConfig", {{"vT", {7, 8, 9}}});
		assert(reply.at("bSuccess") == true);
		assert(transform.getAngles().isApprox(Vector3d(0.2, -0.3, 0.4)));
		reply = command(transport, module, "saveConfig");
		assert(reply.at("bSuccess") == true);
		const json saved = readConfig(path);
		assertSavedPose(saved.at("mount"), Vector3d(7, 8, 9), transform.getRotation());
		assert(!saved.at("mount").contains("vAngle"));
		assert(saved.at("unrelated") == "preserve");
		JsonCfg reloadedCfg;
		assert(reloadedCfg.readFromFile(path));
		w_TransformRigid reloaded;
		reloaded.setName("mount");
		reloaded.setConfig(&reloadedCfg, &(*reloadedCfg.getJson())["mount"]);
		assert(reloaded.loadConfig());
		assert(reloaded.getPose().matrix().isApprox(transform.getPose().matrix()));
		assert(reloaded.getAngles().isApprox(transform.getAngles()));
		const size_t beforeIgnored = transport.m_replies.size();
		module.jsonCmd({{"cmd", "unsupported"}}, &transport);
		module.jsonCmd({{"cmd", 3}}, &transport);
		module.jsonCmd(json::array(), &transport);
		module.jsonCmd({{"cmd", "setConfig"}, {"config", {{"vT", {0, 0, 0}}}}}, nullptr);
		assert(transport.m_replies.size() == beforeIgnored);
		assert(transform.getTranslation().isApprox(Vector3d(7, 8, 9)));
		w_TransformRigid unconfigured;
		unconfigured.jsonCmd({{"cmd", "saveConfig"}}, &transport);
		assert(transport.m_replies.back().at("bSuccess") == false);
		assert(transport.m_replies.back().contains("error"));
		assert(std::remove(path) == 0);
	}
#endif

	void addModules(InstanceMgr &instances, JsonCfg &cfg)
	{
		for (auto &entry : cfg.getJson()->items())
		{
			assert(instances.addModule(entry.key(), &cfg, &entry.value()));
		}
		assert(instances.initAll());
	}

	void testTree(bool childrenFirst)
	{
		JsonCfg cfg;
		cfg.setJson({
			{"aChild", {{"class", "w_TransformRigid"}, {"vT", {1, 0, 0}}}},
		             {"zParent",
		              {{"class", "w_TransformRigid"},
		               {"vT", {10, 0, 0}},
		               {"vR", {0, 0, std::sqrt(0.5), std::sqrt(0.5)}}}},
		             {"bLeaf",
		              {{"class", "w_TransformRigid"},
		               {"vT", {0, 2, 0}},
		               {"w_TransformRigidParent", "aChild"}}}
		});
		json &config = *cfg.getJson();
		if (childrenFirst)
		{
			config["zParent"]["w_TransformRigidChildren"] = {"aChild", "aChild"};
		}
		else
		{
			config["aChild"]["w_TransformRigidParent"] = "zParent";
		}
		InstanceMgr instances;
		addModules(instances, cfg);
		assert(instances.linkAll());
		auto *parent = static_cast<w_TransformRigid *>(instances.findModule("zParent"));
		auto *child = static_cast<w_TransformRigid *>(instances.findModule("aChild"));
		auto *leaf = static_cast<w_TransformRigid *>(instances.findModule("bLeaf"));
		assert(child->getPoseCombined().translation().isApprox(Vector3d(10, 1, 0)));
		assert(leaf->getPoseCombined().translation().isApprox(Vector3d(8, 1, 0)));
		parent->setTranslation(20, 0, 0);
		assert(leaf->getPoseCombinedf().translation().isApprox(Vector3f(18, 1, 0)));
		assert(parent->saveConfig(false));
		assert(config["zParent"]["vT"] == json({20, 0, 0}));
	}

	void testInvalidTrees(void)
	{
		const vector<json> configs = {
		    {{"a", {{"class", "w_TransformRigid"}, {"w_TransformRigidParent", "missing"}}}},
		    {{"a", {{"class", "w_TransformRigid"}, {"w_TransformRigidParent", "a"}}}},
		    {{"a", {{"class", "w_TransformRigid"}, {"w_TransformRigidChildren", {"missing"}}}}},
		    {{"a", {{"class", "w_TransformRigid"}, {"w_TransformRigidParent", "b"}}},
		     {"b", {{"class", "w_TransformRigid"}, {"w_TransformRigidParent", "a"}}}},
		    {{"a", {{"class", "w_TransformRigid"}, {"w_TransformRigidChildren", {"c"}}}},
		     {"b", {{"class", "w_TransformRigid"}, {"w_TransformRigidChildren", {"c"}}}},
		     {"c", {{"class", "w_TransformRigid"}}}}
		};
		for (const json &config : configs)
		{
			JsonCfg cfg;
			cfg.setJson(config);
			InstanceMgr instances;
			addModules(instances, cfg);
			assert(!instances.linkAll());
		}
	}

	void testWorker(void)
	{
		JsonCfg cfg;
		cfg.setJson({{"root", {{"class", "w_TransformRigid"}}},
		             {"child", {{"class", "w_TransformRigid"}, {"thread", {{"fps", 1}}}}}});
		w_TransformHarness parent;
		w_TransformHarness child;
		parent.setName("root");
		child.setName("child");
		parent.setConfig(&cfg, &(*cfg.getJson())["root"]);
		child.setConfig(&cfg, &(*cfg.getJson())["child"]);
		assert(parent.loadConfig());
		assert(child.loadConfig());
		child.parent(parent);
		assert(child.start());
		parent.setTranslation(3, 4, 5);
		assert(child.m_wakeups.load() > 0);
		for (unsigned i = 0;
		     i < 200 && !child.cachedPose().translation().isApprox(Vector3d(3, 4, 5)); ++i)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		assert(child.cachedPose().translation().isApprox(Vector3d(3, 4, 5)));
		child.stop();
	}

	void testFileLinkOrder(void)
	{
		char path[] = "/tmp/openkai-transform-cloud-XXXXXX";
		const int fd = mkstemp(path);
		assert(fd >= 0);
		close(fd);
		GEOMETRY_POINT point;
		point.m_vP = Vector3f(1, 0, 0);
		point.m_tStamp = 1;
		assert(w_PCLFile::savePLY(path, {point}));
		JsonCfg cfg;
		cfg.setJson({
			{"aFile", {{"class", "w_PCLFile"}, {"vfName", {path}},
		               {"w_TransformRigid", "zMount"}, {"d_PCLFrameOut", "cloud"}}},
		             {"zMount", {{"class", "w_TransformRigid"}, {"vT", {0, 2, 0}},
		               {"w_TransformRigidParent", "zParent"}}},
		             {"zParent", {{"class", "w_TransformRigid"}, {"vT", {10, 0, 0}}}},
		             {"cloud", {{"class", "d_PCLFrame"}}}
		});
		json &config = *cfg.getJson();
		InstanceMgr instances;
		for (const char *name : {"aFile", "zMount", "zParent"})
		{
			assert(instances.addModule(name, &cfg, &config[name]));
		}
		assert(instances.addDataObject("cloud", &cfg, &config["cloud"]));
		assert(instances.initAll());
		assert(instances.linkAll());
		auto *file = static_cast<w_PCLFile *>(instances.findModule("aFile"));
		assert(file->start());
		vector<GEOMETRY_POINT> points;
		static_cast<d_PCLFrame *>(instances.findDataObject("cloud"))->get(points);
		assert(points.size() == 1);
		assert(points[0].m_vP.isApprox(Vector3f(11, 2, 0)));
		file->stop();
		assert(std::remove(path) == 0);
	}

	void testPointCloud(bool stream)
	{
		JsonCfg cfg;
		cfg.setJson({
			{"parent", {{"class", "w_TransformRigid"}, {"vT", {10, 0, 0}}}},
		             {"mount",
		              {{"class", "w_TransformRigid"},
		               {"vT", {0, 2, 0}},
		               {"w_TransformRigidParent", "parent"}}},
		             {"in", {{"class", "d_PCLFrame"}}},
		             {"out", {{"class", "d_PCLFrame"}}},
		             {"merge",
		              {{"class", "w_PCMerge"},
		               {"w_TransformRigid", "mount"},
		               {"d_PCLFrameVectorIn", {"in"}},
		               {"d_PCLFrameOut", "out"}}}
		});
		json &config = *cfg.getJson();
		InstanceMgr instances;
		assert(instances.addModule("mount", &cfg, &config["mount"]));
		assert(instances.addModule("parent", &cfg, &config["parent"]));
		assert(instances.addDataObject("in", &cfg, &config["in"]));
		assert(instances.addDataObject("out", &cfg, &config["out"]));
		assert(instances.initAll());
		assert(instances.linkAll());
		w_MergeHarness merge;
		merge.setName("merge");
		merge.setConfig(&cfg, &config["merge"]);
		assert(merge.loadConfig());
		assert(merge.link(&instances));
		auto *pFrameout = static_cast<d_PCLFrame *>(instances.findDataObject("in"));
		auto *pFramein = static_cast<d_PCLFrame *>(instances.findDataObject("out"));
		GEOMETRY_POINT point;
		point.m_vP = Vector3f(1, 0, 0);
		point.m_tStamp = 1;
		if (stream)
		{
			assert(pFrameout->clear(3));
			pFrameout->add({point}, 1);
		}
		else
		{
			pFrameout->set({point}, 1);
		}
		assert(merge.start());
		for (unsigned i = 0; i < 200 && pFramein->getTstamp() != pFrameout->getTstamp(); ++i)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		merge.join();
		vector<GEOMETRY_POINT> points;
		pFramein->get(points);
		assert(points.size() == 1);
		assert(points[0].m_vP.isApprox(Vector3f(11, 2, 0)));
		config["merge"]["w_TransformRigid"] = "missing";
		assert(!merge.link(&instances));
		config["merge"].erase("w_TransformRigid");
		assert(merge.link(&instances));
		if (stream)
		{
			// Wrap the ring with an invalid return between valid points. The
			// merged frame must preserve their arrival order, not slot order.
			pFrameout->add({{{2, 0, 0}, {0, 1, 0}, 2},
				{{0, 0, 0}, {0, 0, 0}, 0}, {{3, 0, 0}, {0, 0, 1}, 3}}, 2);
		}
		else
		{
			pFrameout->set({point}, 2);
		}
		assert(merge.start());
		for (unsigned i = 0; i < 200 && pFramein->getTstamp() != pFrameout->getTstamp(); ++i)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		merge.join();
		pFramein->get(points);
		if (stream)
		{
			assert(points.size() == 2);
			assert(points[0].m_vP.isApprox(Vector3f(2, 0, 0)));
			assert(points[1].m_vP.isApprox(Vector3f(3, 0, 0)));
			assert(points[0].m_tStamp == 2 && points[1].m_tStamp == 3);
		}
		else
		{
			assert(points.size() == 1);
			assert(points[0].m_vP.isApprox(point.m_vP));
		}
	}
}

int main()
{
	testPose();
#ifdef WITH_PROTOCOL
	testJSONCmd();
#endif
#if defined(WITH_VISION) && defined(USE_OPENCV)
	testRGBDTransform();
#endif
	testTree(false);
	testTree(true);
	testInvalidTrees();
	testWorker();
	testPointCloud(false);
	testPointCloud(true);
	testFileLinkOrder();
	testConsumerConfigIsolation<w_PCMerge>("w_PCMerge", {{"rVoxel", 0.25}});
#ifdef WITH_SLAM
	testConsumerConfigIsolation<w_SLAMBase>(
	    "w_SLAMBase", {{"bAutoStart", false}, {"tConfidenceTimeoutNs", 1234}});
#endif
#ifdef WITH_SENSOR
	testConsumerConfigIsolation<w_Airy>("w_Airy", {{"bReflectivity", false}});
	testConsumerConfigIsolation<w_E1R>("w_E1R", {{"bReflectivity", false}});
	testConsumerConfigIsolation<w_Livox1>("w_Livox1", {{"lvxIP", "127.0.0.2"},
		{"bIMUPreview", true}, {"bIMUStab", true}}, {{"bIMUStab", false}});
	testConsumerConfigIsolation<w_Livox2>("w_Livox2", {{"lvxIP", "127.0.0.2"},
		{"bIMUPreview", true}, {"bIMUStab", true}}, {{"bIMUStab", false}});
#endif
	std::cout << "Rigid transform tests passed\n";
}
