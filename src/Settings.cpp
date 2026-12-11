#include "Settings.h"

namespace Settings
{
	namespace
	{
		std::atomic<std::shared_ptr<const Values>> g_values{ std::make_shared<const Values>() };

		constexpr auto kIniPath = "Data/SKSE/Plugins/LongRestPowers.ini"sv;

		// "section.key" (lowercase) -> raw value
		using IniMap = std::map<std::string, std::string>;

		std::string Trim(std::string_view a_str)
		{
			const auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
			auto       begin = std::find_if_not(a_str.begin(), a_str.end(), isSpace);
			auto       end = std::find_if_not(a_str.rbegin(), std::string_view::reverse_iterator(begin), isSpace).base();
			return begin < end ? std::string(begin, end) : std::string{};
		}

		std::string Lower(std::string a_str)
		{
			std::ranges::transform(a_str, a_str.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return a_str;
		}

		// Values are written on one line, so line breaks are replaced with spaces.
		std::string SingleLine(std::string a_str)
		{
			std::ranges::replace(a_str, '\r', ' ');
			std::ranges::replace(a_str, '\n', ' ');
			return a_str;
		}

		// Minimal INI reader: [sections], key = value, and full-line ; or # comments.
		// Inline comments are not stripped, so values may contain ';'.
		IniMap ReadIni(const std::filesystem::path& a_path)
		{
			IniMap        map;
			std::ifstream file(a_path);
			if (!file) {
				logger::warn("Could not open {}; using defaults", a_path.string());
				return map;
			}

			std::string line;
			std::string section;
			while (std::getline(file, line)) {
				auto text = Trim(line);
				if (text.empty() || text.front() == ';' || text.front() == '#') {
					continue;
				}
				if (text.front() == '[' && text.back() == ']') {
					section = Lower(Trim(std::string_view(text).substr(1, text.size() - 2)));
					continue;
				}
				const auto eq = text.find('=');
				if (eq == std::string::npos) {
					continue;
				}
				auto key = Lower(Trim(std::string_view(text).substr(0, eq)));
				auto value = Trim(std::string_view(text).substr(eq + 1));
				map[section + "." + key] = std::move(value);
			}
			return map;
		}

		float GetFloat(const IniMap& a_ini, const std::string& a_key, float a_default)
		{
			const auto it = a_ini.find(a_key);
			if (it == a_ini.end() || it->second.empty()) {
				return a_default;
			}
			try {
				return std::stof(it->second);
			} catch (...) {
				logger::warn("Invalid number for {}: '{}'; using {}", a_key, it->second, a_default);
				return a_default;
			}
		}

		bool GetBool(const IniMap& a_ini, const std::string& a_key, bool a_default)
		{
			const auto it = a_ini.find(a_key);
			if (it == a_ini.end() || it->second.empty()) {
				return a_default;
			}
			const auto value = Lower(it->second);
			if (value == "1" || value == "true" || value == "yes" || value == "on") {
				return true;
			}
			if (value == "0" || value == "false" || value == "no" || value == "off") {
				return false;
			}
			logger::warn("Invalid boolean for {}: '{}'; using {}", a_key, it->second, a_default);
			return a_default;
		}

		std::string GetString(const IniMap& a_ini, const std::string& a_key, const std::string& a_default)
		{
			const auto it = a_ini.find(a_key);
			return it == a_ini.end() ? a_default : it->second;
		}

		// Comma-separated list of "Plugin.esp|0xFormID". Entries whose plugin isn't
		// loaded are kept (unresolved), so saving from the menu never drops them.
		std::vector<Exclusion> ParseExclusionList(std::string_view a_list)
		{
			std::vector<Exclusion> result;
			std::size_t            start = 0;
			while (start <= a_list.size()) {
				const auto comma = a_list.find(',', start);
				const auto entry = Trim(a_list.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start));
				start = comma == std::string_view::npos ? a_list.size() + 1 : comma + 1;
				if (entry.empty()) {
					continue;
				}

				std::string error;
				if (auto parsed = ParseExclusion(entry, &error)) {
					logger::info("Excluding {} ({})", FormatExclusion(*parsed), parsed->name);
					result.push_back(std::move(*parsed));
					continue;
				}

				// Keep well-formed entries for plugins that aren't loaded right now.
				const auto bar = entry.find('|');
				RE::FormID localID = 0;
				if (bar != std::string::npos) {
					auto idText = Trim(std::string_view(entry).substr(bar + 1));
					if (idText.starts_with("0x") || idText.starts_with("0X")) {
						idText.erase(0, 2);
					}
					const auto [ptr, ec] = std::from_chars(idText.data(), idText.data() + idText.size(), localID, 16);
					if (ec == std::errc{} && ptr == idText.data() + idText.size()) {
						logger::warn("Exclusion '{}' kept but inactive: {}", entry, error);
						result.push_back(Exclusion{ Trim(std::string_view(entry).substr(0, bar)), localID, 0, {} });
						continue;
					}
				}
				logger::warn("Exclusion '{}' skipped: {}", entry, error);
			}
			return result;
		}

		void ApplyLogLevel(bool a_verbose)
		{
			if (auto log = spdlog::default_logger()) {
				const auto level = a_verbose ? spdlog::level::debug : spdlog::level::info;
				log->set_level(level);
				log->flush_on(level);
			}
		}
	}

	std::shared_ptr<const Values> Get()
	{
		return g_values.load();
	}

	void Set(Values a_values)
	{
		a_values.minRestHours = std::clamp(a_values.minRestHours, kMinRestHoursLow, kMinRestHoursHigh);
		a_values.minHoursBetweenRests = std::clamp(a_values.minHoursBetweenRests, kBetweenRestsLow, kBetweenRestsHigh);
		a_values.restoreMessage = SingleLine(std::move(a_values.restoreMessage));

		a_values.excluded.clear();
		for (const auto& exclusion : a_values.exclusions) {
			if (exclusion.formID != 0) {
				a_values.excluded.insert(exclusion.formID);
			}
		}

		const bool verbose = a_values.verboseLogging;
		g_values.store(std::make_shared<const Values>(std::move(a_values)));
		ApplyLogLevel(verbose);
	}

	void Load()
	{
		const auto ini = ReadIni(std::filesystem::path(kIniPath));
		Values     v;

		v.minRestHours = GetFloat(ini, "rest.fminresthours", v.minRestHours);
		v.countInterruptedRest = GetBool(ini, "rest.bcountinterruptedrest", v.countInterruptedRest);
		v.minHoursBetweenRests = GetFloat(ini, "rest.fminhoursbetweenrests", v.minHoursBetweenRests);

		v.showRestoreMessage = GetBool(ini, "feedback.bshowrestoremessage", v.showRestoreMessage);
		v.restoreMessage = GetString(ini, "feedback.srestoremessage", v.restoreMessage);

		v.exclusions = ParseExclusionList(GetString(ini, "powers.sexcluded", ""));

		v.verboseLogging = GetBool(ini, "debug.bverboselogging", v.verboseLogging);

		Set(std::move(v));

		const auto s = Get();
		logger::info(
			"Settings: minRestHours={}, countInterruptedRest={}, minHoursBetweenRests={}, showRestoreMessage={}, excluded={}, verbose={}",
			s->minRestHours, s->countInterruptedRest, s->minHoursBetweenRests,
			s->showRestoreMessage, s->excluded.size(), s->verboseLogging);
	}

	bool Save()
	{
		const auto s = Get();

		std::string excluded;
		for (const auto& exclusion : s->exclusions) {
			if (!excluded.empty()) {
				excluded += ", ";
			}
			excluded += FormatExclusion(exclusion);
		}

		const auto path = std::filesystem::path(kIniPath);
		std::error_code ec;
		std::filesystem::create_directories(path.parent_path(), ec);

		std::ofstream file(path, std::ios::trunc);
		if (!file) {
			logger::error("Could not write {}", path.string());
			return false;
		}

		file << std::format(
			"; Long Rest Powers\n"
			"; Greater powers recharge after a long rest instead of 24 game hours after each use.\n"
			"; This file is rewritten when you save from the in-game menu.\n"
			"\n"
			"[Rest]\n"
			"; Game hours of sleep needed for a long rest\n"
			"fMinRestHours = {:.2f}\n"
			"; Count a sleep that was interrupted, if it still lasted fMinRestHours\n"
			"bCountInterruptedRest = {}\n"
			"; Game hours that must pass between two long rests (0 = no limit)\n"
			"fMinHoursBetweenRests = {:.2f}\n"
			"\n"
			"[Feedback]\n"
			"; HUD message when powers are restored\n"
			"bShowRestoreMessage = {}\n"
			"sRestoreMessage = {}\n"
			"\n"
			"[Powers]\n"
			"; Greater powers to leave on vanilla 24-hour cooldowns.\n"
			"; Format: Plugin.esp|0xFormID, comma-separated. The FormID is the plugin-local ID\n"
			"; (drop the load-order prefix), e.g. Skyrim.esm|0x0001ABCD\n"
			"sExcluded = {}\n"
			"\n"
			"[Debug]\n"
			"; Log every cast-gate decision and rest check to LongRestPowers.log\n"
			"bVerboseLogging = {}\n",
			s->minRestHours, s->countInterruptedRest, s->minHoursBetweenRests,
			s->showRestoreMessage, s->restoreMessage, excluded, s->verboseLogging);

		file.flush();
		if (!file) {
			logger::error("Error while writing {}", path.string());
			return false;
		}
		logger::info("Saved settings to {}", path.string());
		return true;
	}

	std::optional<Exclusion> ParseExclusion(std::string_view a_text, std::string* a_error)
	{
		const auto fail = [&](std::string a_reason) -> std::optional<Exclusion> {
			if (a_error) {
				*a_error = std::move(a_reason);
			}
			return std::nullopt;
		};

		const auto entry = Trim(a_text);
		const auto bar = entry.find('|');
		if (bar == std::string::npos) {
			return fail("use the form Plugin.esp|0xFormID");
		}

		auto plugin = Trim(std::string_view(entry).substr(0, bar));
		auto idText = Trim(std::string_view(entry).substr(bar + 1));
		if (idText.starts_with("0x") || idText.starts_with("0X")) {
			idText.erase(0, 2);
		}
		if (plugin.empty() || idText.empty()) {
			return fail("use the form Plugin.esp|0xFormID");
		}

		RE::FormID localID = 0;
		const auto [ptr, ec] = std::from_chars(idText.data(), idText.data() + idText.size(), localID, 16);
		if (ec != std::errc{} || ptr != idText.data() + idText.size()) {
			return fail("the FormID is not a valid hex number");
		}

		auto* dataHandler = RE::TESDataHandler::GetSingleton();
		if (!dataHandler) {
			return fail("game data is not loaded yet");
		}
		if (!dataHandler->LookupModByName(plugin)) {
			return fail(std::format("{} is not loaded", plugin));
		}

		auto* form = dataHandler->LookupForm(localID, plugin);
		auto* spell = form ? form->As<RE::SpellItem>() : nullptr;
		if (!spell) {
			return fail("no spell with that FormID in that plugin");
		}
		if (spell->GetSpellType() != RE::MagicSystem::SpellType::kPower) {
			return fail(std::format("{} is not a greater power", spell->GetName()));
		}

		return Exclusion{ std::move(plugin), localID, spell->GetFormID(), spell->GetName() };
	}

	std::string FormatExclusion(const Exclusion& a_exclusion)
	{
		return std::format("{}|0x{:06X}", a_exclusion.plugin, a_exclusion.localID);
	}
}
