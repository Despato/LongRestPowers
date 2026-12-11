#pragma once

namespace Settings
{
	// One "Plugin.esp|0xFormID" entry from [Powers] sExcluded.
	struct Exclusion
	{
		std::string plugin;
		RE::FormID  localID{ 0 };
		RE::FormID  formID{ 0 };  // runtime FormID; 0 if the plugin isn't loaded
		std::string name;         // spell name, for display
	};

	struct Values
	{
		// [Rest]
		float minRestHours{ 8.0f };
		bool  countInterruptedRest{ false };
		float minHoursBetweenRests{ 16.0f };

		// [Feedback]
		bool        showRestoreMessage{ true };
		std::string restoreMessage{ "Your powers are restored." };

		// [Powers]
		std::vector<Exclusion>         exclusions;  // as written in the INI, in order
		std::unordered_set<RE::FormID> excluded;    // resolved runtime FormIDs, rebuilt by Set()

		// [Debug]
		bool verboseLogging{ false };
	};

	// Allowed ranges, shared by the INI loader and the in-game menu.
	inline constexpr float kMinRestHoursLow = 0.5f;
	inline constexpr float kMinRestHoursHigh = 24.0f;
	inline constexpr float kBetweenRestsLow = 0.0f;
	inline constexpr float kBetweenRestsHigh = 72.0f;

	// Thread-safe snapshot of the current settings. Game threads and the menu's
	// render thread both read this, so values are swapped whole, never edited in place.
	[[nodiscard]] std::shared_ptr<const Values> Get();

	// Publishes new values: clamps ranges, rebuilds `excluded`, applies the log level.
	void Set(Values a_values);

	// Reads Data/SKSE/Plugins/LongRestPowers.ini. Call at kDataLoaded or later,
	// because exclusions need plugins and forms to be loaded.
	void Load();

	// Writes the current values back to the INI. Returns false on failure.
	bool Save();

	// Parses and resolves one "Plugin.esp|0xFormID" entry. On failure returns
	// std::nullopt and, if a_error is set, a short reason.
	[[nodiscard]] std::optional<Exclusion> ParseExclusion(std::string_view a_text, std::string* a_error = nullptr);

	// "Plugin.esp|0x0001ABCD"
	[[nodiscard]] std::string FormatExclusion(const Exclusion& a_exclusion);
}
