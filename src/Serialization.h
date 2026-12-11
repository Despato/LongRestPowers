#pragma once

namespace Serialization
{
	inline constexpr std::uint32_t kUniqueID = 'LRPW';
	inline constexpr std::uint32_t kStateRecord = 'STAT';
	inline constexpr std::uint32_t kStateVersion = 1;

	void Save(SKSE::SerializationInterface* a_intfc);
	void Load(SKSE::SerializationInterface* a_intfc);
	void Revert(SKSE::SerializationInterface* a_intfc);
}
