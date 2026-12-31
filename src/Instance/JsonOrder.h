#ifndef OPENKAI_INSTANCE_JSON_ORDER_H
#define OPENKAI_INSTANCE_JSON_ORDER_H

#include "../Dependencies/json.h"

#include <string>

namespace kai
{
	[[gnu::visibility("hidden")]] std::string dumpJsonValue(const nlohmann::json &node,
	                                                       int indent);

	// Private to the library. Keep the public json type and callback signatures unchanged.
	class [[gnu::visibility("hidden")]] JsonOrder
	{
	public:
		enum class Reply
		{
			Actuator,
			Sensor,
			Status
		};

		// Scope a single virtual send. A caller's own JSON is opaque even when
		// it has the same fields as a module response.
		JsonOrder(const nlohmann::json &message, Reply reply)
		    : m_message(message), m_reply(reply), m_pPrevious(m_pActiveReply)
		{
			m_pActiveReply = this;
		}

		~JsonOrder()
		{
			m_pActiveReply = m_pPrevious;
		}

		JsonOrder(const JsonOrder &) = delete;
		JsonOrder &operator=(const JsonOrder &) = delete;

		static std::string dumpConfig(const nlohmann::json &document, int indent);
		static std::string dumpReply(const nlohmann::json &message);
		static std::string dumpErrors(const nlohmann::json &errors, const std::string &owner);
		static bool actuatorIdFirst(const nlohmann::json &patch);

	private:
		// Virtual sends can nest or throw. Restore this thread's borrowed
		// pointer on exit without altering the message or endpoint.
		inline static thread_local const JsonOrder *m_pActiveReply = nullptr;

		const nlohmann::json &m_message;
		Reply m_reply;
		const JsonOrder *m_pPrevious;
	};
}

#endif
