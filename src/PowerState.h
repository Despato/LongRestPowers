#pragma once

// Tracks which greater powers the player has spent since the last long rest.
// This set, not the engine's 24-hour cast-power list, decides availability.
class PowerState
{
public:
	struct Snapshot
	{
		float                   lastRestHours;
		std::vector<RE::FormID> spent;
	};

	// lastRestHours value meaning "no long rest yet".
	static constexpr float kNeverRested = -1.0e9f;

	[[nodiscard]] static PowerState& Get();

	[[nodiscard]] bool IsSpent(RE::FormID a_id) const;
	void               MarkSpent(RE::FormID a_id);

	// Clears the spent set without counting as a long rest (menu button).
	void RestoreAll();

	void OnSleepStart();
	void OnSleepStop(bool a_interrupted);

	// Serialization
	[[nodiscard]] Snapshot GetSnapshot() const;
	void                   Restore(float a_lastRestHours, std::vector<RE::FormID> a_spent);
	void                   Reset();

private:
	PowerState() = default;

	mutable std::mutex             lock_;
	std::unordered_set<RE::FormID> spent_;
	float                          sleepStartHours_{ -1.0f };
	float                          lastRestHours_{ kNeverRested };
};

// True for greater powers (SpellType::kPower) that are not on the exclusion list.
[[nodiscard]] bool IsTrackedPower(const RE::SpellItem* a_spell);
