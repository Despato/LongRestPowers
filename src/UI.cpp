#include "UI.h"

#include "PowerState.h"
#include "Settings.h"

// SKSE Menu Framework 3 API header. It binds every call at runtime through
// GetProcAddress, so there is no import library and no hard dependency.
// Include it in this file only: it pulls in <windows.h>.
#include "SKSEMenuFramework.h"

namespace UI
{
	namespace
	{
		// The v3 header puts the whole ImGui API in namespace ImGuiMCP.
		namespace ImGui = ImGuiMCP;
		using ImGuiMCP::ImVec4;

		// Working copy, touched only on the render thread. Every edit is published with
		// Settings::Set(), so changes apply in game immediately.
		Settings::Values g_draft;
		bool             g_synced = false;

		// Shared with the framework's open/close event, which may run on another thread.
		std::atomic<bool> g_unsaved{ false };
		std::atomic<bool> g_resyncRequested{ false };

		SKSEMenuFramework::Model::Event* g_menuEvents = nullptr;

		char        g_messageBuf[256]{};
		char        g_newExclusionBuf[128]{};
		std::string g_exclusionError;
		std::string g_status;

		void SyncFromSettings()
		{
			g_draft = *Settings::Get();
			strncpy_s(g_messageBuf, g_draft.restoreMessage.c_str(), _TRUNCATE);
			g_synced = true;
		}

		void Publish()
		{
			g_draft.restoreMessage = g_messageBuf;
			Settings::Set(g_draft);
			g_draft = *Settings::Get();  // pick up clamping and the rebuilt exclusion set
			g_unsaved = true;
			g_status.clear();
		}

		bool RenderRestSection()
		{
			bool changed = false;
			ImGui::SeparatorText("Long rest");

			changed |= ImGui::SliderFloat("Minimum sleep (game hours)", &g_draft.minRestHours,
				Settings::kMinRestHoursLow, Settings::kMinRestHoursHigh, "%.1f");
			ImGui::SetItemTooltip("How long you must sleep for it to count as a long rest.\nCtrl+click to type a value.");

			changed |= ImGui::Checkbox("Interrupted sleep can count", &g_draft.countInterruptedRest);
			ImGui::SetItemTooltip("If on, a sleep that was interrupted still counts,\nas long as it lasted the minimum.");

			changed |= ImGui::SliderFloat("Hours between long rests", &g_draft.minHoursBetweenRests,
				Settings::kBetweenRestsLow, Settings::kBetweenRestsHigh, "%.1f");
			ImGui::SetItemTooltip("Game hours that must pass after one long rest before the next.\n0 = no limit. D&D 5e uses one long rest per 24 hours.");

			return changed;
		}

		bool RenderFeedbackSection()
		{
			bool changed = false;
			ImGui::SeparatorText("Feedback");

			changed |= ImGui::Checkbox("Show a message when powers are restored", &g_draft.showRestoreMessage);

			ImGui::BeginDisabled(!g_draft.showRestoreMessage);
			changed |= ImGui::InputText("Message", g_messageBuf, sizeof(g_messageBuf));
			ImGui::EndDisabled();

			return changed;
		}

		bool RenderExclusionSection()
		{
			bool changed = false;
			ImGui::SeparatorText("Excluded powers");
			ImGui::TextWrapped("%s", "These greater powers keep the vanilla 24-hour cooldown.");

			if (g_draft.exclusions.empty()) {
				ImGui::TextDisabled("%s", "None");
			}

			for (std::size_t i = 0; i < g_draft.exclusions.size(); ++i) {
				const auto& exclusion = g_draft.exclusions[i];
				const auto  id = std::format("exclusion{}", i);

				ImGui::PushID(id.c_str());
				const bool remove = ImGui::Button("Remove");
				ImGui::SameLine();
				if (exclusion.formID != 0) {
					ImGui::Text("%s  (%s)", exclusion.name.c_str(), Settings::FormatExclusion(exclusion).c_str());
				} else {
					ImGui::TextDisabled("%s  (inactive: plugin not loaded)", Settings::FormatExclusion(exclusion).c_str());
				}
				ImGui::PopID();

				if (remove) {
					g_draft.exclusions.erase(g_draft.exclusions.begin() + static_cast<std::ptrdiff_t>(i));
					changed = true;
					break;  // the list changed; draw the rest next frame
				}
			}

			ImGui::InputTextWithHint("##newExclusion", "Skyrim.esm|0x0001ABCD", g_newExclusionBuf, sizeof(g_newExclusionBuf));
			ImGui::SameLine();
			if (ImGui::Button("Add")) {
				std::string error;
				if (auto parsed = Settings::ParseExclusion(g_newExclusionBuf, &error)) {
					const bool duplicate = std::ranges::any_of(g_draft.exclusions, [&](const auto& e) {
						return e.formID == parsed->formID;
					});
					if (duplicate) {
						g_exclusionError = std::format("{} is already excluded", parsed->name);
					} else {
						g_draft.exclusions.push_back(std::move(*parsed));
						g_newExclusionBuf[0] = '\0';
						g_exclusionError.clear();
						changed = true;
					}
				} else {
					g_exclusionError = std::move(error);
				}
			}
			ImGui::SetItemTooltip("Plugin name, a bar, then the power's FormID without the load-order prefix.");

			if (!g_exclusionError.empty()) {
				ImGui::TextColored(ImVec4{ 1.0f, 0.45f, 0.4f, 1.0f }, "%s", g_exclusionError.c_str());
			}

			return changed;
		}

		bool RenderDebugSection()
		{
			ImGui::SeparatorText("Debug");
			const bool changed = ImGui::Checkbox("Verbose logging", &g_draft.verboseLogging);
			ImGui::SetItemTooltip("Log every cast check and rest check to LongRestPowers.log.");
			return changed;
		}

		void RenderStatusSection()
		{
			ImGui::SeparatorText("Current game");

			const auto snapshot = PowerState::Get().GetSnapshot();

			if (snapshot.lastRestHours <= PowerState::kNeverRested) {
				ImGui::Text("%s", "Last long rest: none yet");
			} else if (auto* calendar = RE::Calendar::GetSingleton()) {
				const float hoursAgo = calendar->GetHoursPassed() - snapshot.lastRestHours;
				ImGui::Text("Last long rest: %.1f game hours ago", hoursAgo);
			}

			if (snapshot.spent.empty()) {
				ImGui::Text("%s", "Spent powers: none");
			} else {
				ImGui::Text("%s", "Spent powers:");
				ImGui::Indent();
				for (const auto id : snapshot.spent) {
					auto* spell = RE::TESForm::LookupByID<RE::SpellItem>(id);
					ImGui::BulletText("%s", spell ? spell->GetName() : std::format("{:08X}", id).c_str());
				}
				ImGui::Unindent();
			}

			ImGui::BeginDisabled(snapshot.spent.empty());
			if (ImGui::Button("Restore all powers now")) {
				PowerState::Get().RestoreAll();
			}
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("Clears spent powers without counting as a long rest. Handy for testing.");
		}

		void RenderSaveRow()
		{
			ImGui::Separator();

			if (ImGui::Button("Save to INI")) {
				if (Settings::Save()) {
					g_unsaved = false;
					g_status = "Saved.";
				} else {
					g_status = "Could not write the INI. See LongRestPowers.log.";
				}
			}
			ImGui::SameLine();
			if (ImGui::Button("Reload from INI")) {
				Settings::Load();
				SyncFromSettings();
				g_unsaved = false;
				g_exclusionError.clear();
				g_status = "Reloaded.";
			}

			if (g_unsaved) {
				ImGui::TextDisabled("%s", "Changes are active now. They are saved when you close the menu.");
			} else if (!g_status.empty()) {
				ImGui::TextDisabled("%s", g_status.c_str());
			}
		}

		void __stdcall Render()
		{
			// Pick up INI changes made outside the menu, unless the user has unsaved edits.
			if (!g_synced || (g_resyncRequested.exchange(false) && !g_unsaved)) {
				SyncFromSettings();
			}

			bool changed = false;
			changed |= RenderRestSection();
			changed |= RenderFeedbackSection();
			changed |= RenderExclusionSection();
			changed |= RenderDebugSection();

			if (changed) {
				Publish();
			}

			RenderStatusSection();
			RenderSaveRow();
		}

		// Menu opened: refresh from the current settings. Menu closed: save unsaved edits,
		// so closing the menu keeps changes the same way an MCM would.
		void __stdcall OnMenuEvent(SKSEMenuFramework::Model::EventType a_type)
		{
			using EventType = SKSEMenuFramework::Model::EventType;
			if (a_type == EventType::kOpenMenu) {
				g_resyncRequested = true;
			} else if (a_type == EventType::kCloseMenu && g_unsaved.exchange(false)) {
				if (!Settings::Save()) {
					g_unsaved = true;  // keep the "unsaved" notice; the log has the error
				}
			}
		}
	}

	void Register()
	{
		// The v3 header looks the framework DLL up lazily, so load order no longer matters.
		// Checking the module handle (not the file path) also works under Mod Organizer 2.
		if (!GetMenuFrameworkModule()) {
			logger::info("SKSE Menu Framework not installed; in-game menu disabled (edit the INI instead)");
			return;
		}

		SKSEMenuFramework::SetSection("Long Rest Powers");
		SKSEMenuFramework::AddSectionItem("Settings", Render);
		g_menuEvents = SKSEMenuFramework::AddEvent(OnMenuEvent, 0.0f);

		logger::info("Registered the SKSE Menu Framework page (framework version {:.2f})",
			SKSEMenuFramework::GetMenuFrameworkVersion());
	}
}
