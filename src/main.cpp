#include "Events.h"
#include "Hooks.h"
#include "Serialization.h"
#include "Settings.h"
#include "UI.h"

namespace
{
	void OnMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		if (a_msg && a_msg->type == SKSE::MessagingInterface::kDataLoaded) {
			Settings::Load();   // INI + exclusion list (needs forms)
			Events::Register(); // spell cast + sleep events
			UI::Register();     // optional SKSE Menu Framework page
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);  // also creates LongRestPowers.log in the SKSE log folder

	logger::info("LongRestPowers loading (game runtime {})", REL::Module::get().version().string("."));

	Hooks::Install();

	auto* serialization = SKSE::GetSerializationInterface();
	serialization->SetUniqueID(Serialization::kUniqueID);
	serialization->SetSaveCallback(Serialization::Save);
	serialization->SetLoadCallback(Serialization::Load);
	serialization->SetRevertCallback(Serialization::Revert);

	if (!SKSE::GetMessagingInterface()->RegisterListener(OnMessage)) {
		logger::critical("Failed to register the SKSE message listener");
		return false;
	}

	logger::info("LongRestPowers loaded");
	return true;
}
