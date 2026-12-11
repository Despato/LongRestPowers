#include "Serialization.h"

#include "PowerState.h"

namespace Serialization
{
	void Save(SKSE::SerializationInterface* a_intfc)
	{
		const auto snapshot = PowerState::Get().GetSnapshot();

		if (!a_intfc->OpenRecord(kStateRecord, kStateVersion)) {
			logger::error("Failed to open co-save record");
			return;
		}

		const auto count = static_cast<std::uint32_t>(snapshot.spent.size());
		bool       ok = a_intfc->WriteRecordData(snapshot.lastRestHours) &&
		          a_intfc->WriteRecordData(count);
		for (const auto id : snapshot.spent) {
			ok = ok && a_intfc->WriteRecordData(id);
		}

		if (!ok) {
			logger::error("Failed to write co-save data");
		} else {
			logger::debug("Saved {} spent power(s)", count);
		}
	}

	void Load(SKSE::SerializationInterface* a_intfc)
	{
		std::uint32_t type = 0;
		std::uint32_t version = 0;
		std::uint32_t length = 0;

		while (a_intfc->GetNextRecordInfo(type, version, length)) {
			if (type != kStateRecord) {
				logger::warn("Unknown co-save record type {:08X}; skipped", type);
				continue;
			}
			if (version != kStateVersion) {
				logger::warn("Co-save record version {} not supported (expected {}); skipped", version, kStateVersion);
				continue;
			}

			float         lastRestHours = 0.0f;
			std::uint32_t count = 0;
			if (a_intfc->ReadRecordData(lastRestHours) != sizeof(lastRestHours) ||
				a_intfc->ReadRecordData(count) != sizeof(count)) {
				logger::error("Co-save record is truncated; state not loaded");
				return;
			}

			std::vector<RE::FormID> spent;
			spent.reserve(count);
			for (std::uint32_t i = 0; i < count; ++i) {
				RE::FormID oldID = 0;
				RE::FormID newID = 0;
				if (a_intfc->ReadRecordData(oldID) != sizeof(oldID)) {
					logger::error("Co-save record is truncated after {} entries", i);
					break;
				}
				// Remaps for load-order changes; fails for plugins that were removed.
				if (a_intfc->ResolveFormID(oldID, newID)) {
					spent.push_back(newID);
				} else {
					logger::info("Dropped spent power {:08X}: its plugin is no longer loaded", oldID);
				}
			}

			PowerState::Get().Restore(lastRestHours, std::move(spent));
		}
	}

	void Revert(SKSE::SerializationInterface*)
	{
		PowerState::Get().Reset();
	}
}
