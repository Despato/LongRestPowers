#include "Events.h"

#include "GameEvents.h"
#include "PowerState.h"

namespace Events
{
	namespace
	{
		class Sink final :
			public RE::BSTEventSink<RE::TESSpellCastEvent>,
			public RE::BSTEventSink<RE::TESSleepStartEvent>,
			public RE::BSTEventSink<RE::TESSleepStopEvent>
		{
		public:
			static Sink* Get()
			{
				static Sink singleton;
				return &singleton;
			}

			// Log only. This event also fires for casts the engine refuses, so spend
			// tracking now happens in the ActorMagicCaster::SpellCast hook instead.
			RE::BSEventNotifyControl ProcessEvent(const RE::TESSpellCastEvent* a_event,
				RE::BSTEventSource<RE::TESSpellCastEvent>*) override
			{
				if (a_event && a_event->object && a_event->object->IsPlayerRef()) {
					auto* spell = RE::TESForm::LookupByID<RE::SpellItem>(a_event->spell);
					if (IsTrackedPower(spell)) {
						logger::debug("[TESSpellCastEvent] {:08X} ({})", spell->GetFormID(), spell->GetName());
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}

			RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStartEvent*,
				RE::BSTEventSource<RE::TESSleepStartEvent>*) override
			{
				PowerState::Get().OnSleepStart();
				return RE::BSEventNotifyControl::kContinue;
			}

			RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent* a_event,
				RE::BSTEventSource<RE::TESSleepStopEvent>*) override
			{
				PowerState::Get().OnSleepStop(a_event && a_event->interrupted);
				return RE::BSEventNotifyControl::kContinue;
			}

		private:
			Sink() = default;
		};
	}

	void Register()
	{
		auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
		if (!holder) {
			logger::critical("ScriptEventSourceHolder unavailable; events not registered");
			return;
		}
		holder->AddEventSink<RE::TESSpellCastEvent>(Sink::Get());
		holder->AddEventSink<RE::TESSleepStartEvent>(Sink::Get());
		holder->AddEventSink<RE::TESSleepStopEvent>(Sink::Get());
		logger::info("Registered spell cast and sleep event sinks");
	}
}
