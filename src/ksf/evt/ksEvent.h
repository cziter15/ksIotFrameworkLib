/*
 *	Copyright (c) 2020-2026, Krzysztof Strehlau
 *
 *	This file is a part of the ksIotFrameworkLib IoT library.
 *	All licensing information can be found inside LICENSE.md file.
 *
 *	https://github.com/cziter15/ksIotFrameworkLib/blob/master/LICENSE
 */

#pragma once

#include <list>
#include <algorithm>
#include <memory>
#include <functional>

#include "ksEventInterface.h"
#include "ksEventHandle.h"

 /*!
	 @brief Defines user event. Usage: DECLARE_KS_EVENT( your_event_name, event parameters... ).
	 @param evtName Name of the event field that will be generated inside class.
	 @param params... Event parameters.
 */
#define DECLARE_KS_EVENT(evtName, ...) \
	std::shared_ptr<ksf::evt::ksEvent<__VA_ARGS__>> evtName {std::make_shared<ksf::evt::ksEvent<__VA_ARGS__>>()};

namespace ksf::evt
{
	/*!
		@brief Base class for multicasting events.
		@tparam Params... Event parameters.
	*/
	template <typename... Params>
	class ksEvent : public evt::ksEventInterface
	{
		protected:
			struct Callback
			{
				std::size_t uid;
				std::function<void(Params...)> function;
				bool active{true};
			};

			mutable std::list<Callback> callbacks;
			mutable std::size_t dispatchDepth{0};										//!< Active dispatch depth.
			std::size_t lastCallbackUID{0};													//!< Last unique callback ID for this event (used as counter).

		public:
			/*!
				@brief Returns whether any callback is bound to this event.
				@return True if any callback is bound to this event. False otherwise.
			*/
			bool isBound() const
			{
				return std::any_of(callbacks.begin(), callbacks.end(),
					[](const auto& cb) { return cb.active; });
			}

			/*!
				@brief Registers event (binds to callback list).
				@param outHandle Reference to outHandle shared ptr (destruction of ksEventHandle object will unbind the event)
				@param function R-value reference to callback function
			*/
			void registerEvent(std::unique_ptr<ksf::evt::ksEventHandle>& outHandle, std::function<void(Params...)>&& function)
			{
				++lastCallbackUID;
				outHandle = std::make_unique<ksf::evt::ksEventHandle>(weak_from_this(), lastCallbackUID);
				callbacks.push_back({lastCallbackUID, std::move(function), true});
			}

			/*!
				@brief Unbinds event callback by specified unique ID. 
				
				This ID is automatically assigned by registerEvent function and
				ksEventHandle uses it to unbind automatically upon destruction.

				@param callbackUID Unique id of the callback to unbind.
			*/
			void unbind(std::size_t callbackUID) override
			{
				for (auto it{callbacks.begin()}; it != callbacks.end(); ++it)
				{
					if (it->uid != callbackUID)
						continue;

					if (dispatchDepth)
						it->active = false;
					else
						callbacks.erase(it);
					return;
				}
			}

			/*!
				@brief Broadcasts event to all bound callbacks.
				@param args Event parameters.
			*/
			void broadcast(Params... params) const
			{
				/* Keep the event alive if a callback releases its last external owner. */
				const auto keepAlive{this->weak_from_this().lock()};

				/* Clean up deferred unbinds when the outermost broadcast exits. */
				struct DispatchGuard
				{
					const ksEvent& event;

					~DispatchGuard()
					{
						if (--event.dispatchDepth == 0)
							event.callbacks.remove_if([](const auto& cb) { return !cb.active; });
					}
				};

				++dispatchDepth;
				DispatchGuard guard{*this};

				/* New registrations are visible to the next dispatch, not this one. */
				auto remaining{callbacks.size()};
				for (auto it{callbacks.begin()};
					remaining != 0 && it != callbacks.end();
					++it, --remaining)
				{
					if (it->active)
						it->function(params...);
				}
			}
	};
}
