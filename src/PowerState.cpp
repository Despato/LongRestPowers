#include "PowerState.h"

#include "Settings.h"

namespace
{
	// The game stores elapsed time as a float count of days, so an 8-hour sleep can
	// measure as 7.9999h. Durations within this margin (3 game minutes) count as met.
	constexpr float kHourTolerance = 0.05f;

	bool AtLeast(float a_hours, float a_required)
	{
		return a_hours + kHourTolerance >= a_required;
	}

	float HoursPassed()
	{
		auto* calendar = RE::Calendar::GetSingleton();
		return calendar ? calendar->GetHoursPassed() : 0.0f;
	}
}

PowerState& PowerState::Get()
{
	static PowerState singleton;
	return singleton;
}

bool PowerState::IsSpent(RE::FormID a_id) const
{
	std::scoped_lock l{ lock_ };
	return spent_.contains(a_id);
}

void PowerState::MarkSpent(RE::FormID a_id)
{
	std::scoped_lock l{ lock_ };
	if (spent_.insert(a_id).second) {
		logger::debug("Power {:08X} marked spent ({} spent)", a_id, spent_.size());
	}
}

void PowerState::OnSleepStart()
{
	std::scoped_lock l{ lock_ };
	sleepStartHours_ = HoursPassed();
	logger::debug("Sleep started at hour {:.2f}", sleepStartHours_);
}

void PowerState::OnSleepStop(bool a_interrupted)
{
	const auto settings = Settings::Get();
	bool        restored = false;

	{
		std::scoped_lock l{ lock_ };

		if (sleepStartHours_ < 0.0f) {
			logger::warn("Sleep stopped without a recorded start; ignoring");
			return;
		}

		const float now = HoursPassed();
		const float slept = now - sleepStartHours_;
		sleepStartHours_ = -1.0f;

		if (lastRestHours_ == kNeverRested) {
			logger::debug("Sleep stopped: slept {:.4f}h, interrupted={}, no long rest yet", slept, a_interrupted);
		} else {
			logger::debug("Sleep stopped: slept {:.4f}h, interrupted={}, {:.4f}h since last long rest",
				slept, a_interrupted, now - lastRestHours_);
		}

		if (!AtLeast(slept, settings->minRestHours)) {
			logger::debug("Not a long rest: slept less than {:.2f}h", settings->minRestHours);
			return;
		}
		if (a_interrupted && !settings->countInterruptedRest) {
			logger::debug("Not a long rest: sleep was interrupted");
			return;
		}
		if (!AtLeast(now - lastRestHours_, settings->minHoursBetweenRests)) {
			logger::debug("Not a long rest: less than {:.2f}h since the last one", settings->minHoursBetweenRests);
			return;
		}

		logger::info("Long rest: restoring {} spent power(s)", spent_.size());
		spent_.clear();
		lastRestHours_ = now;
		restored = true;
	}

	// Outside the lock: the HUD call does not need our state.
	if (restored && settings->showRestoreMessage && !settings->restoreMessage.empty()) {
		RE::SendHUDMessage::ShowHUDMessage(settings->restoreMessage.c_str());
	}
}

PowerState::Snapshot PowerState::GetSnapshot() const
{
	std::scoped_lock l{ lock_ };
	return Snapshot{ lastRestHours_, std::vector<RE::FormID>(spent_.begin(), spent_.end()) };
}

void PowerState::Restore(float a_lastRestHours, std::vector<RE::FormID> a_spent)
{
	std::scoped_lock l{ lock_ };
	lastRestHours_ = a_lastRestHours;
	spent_ = std::unordered_set<RE::FormID>(a_spent.begin(), a_spent.end());
	sleepStartHours_ = -1.0f;
	logger::info("Loaded state: {} spent power(s), last long rest at hour {:.2f}", spent_.size(), lastRestHours_);
}

void PowerState::RestoreAll()
{
	std::scoped_lock l{ lock_ };
	logger::info("Restoring {} spent power(s) from the menu", spent_.size());
	spent_.clear();
}

void PowerState::Reset()
{
	std::scoped_lock l{ lock_ };
	spent_.clear();
	sleepStartHours_ = -1.0f;
	lastRestHours_ = kNeverRested;
}

bool IsTrackedPower(const RE::SpellItem* a_spell)
{
	return a_spell &&
	       a_spell->GetSpellType() == RE::MagicSystem::SpellType::kPower &&
	       !Settings::Get()->excluded.contains(a_spell->GetFormID());
}
