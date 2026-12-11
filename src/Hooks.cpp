#include "Hooks.h"

#include "PowerState.h"

namespace Hooks
{
	namespace
	{
		using Reason = RE::MagicSystem::CannotCastReason;

		const char* ReasonName(const Reason* a_reason)
		{
			if (!a_reason) {
				return "none";
			}
			switch (*a_reason) {
			case Reason::kOK:
				return "OK";
			case Reason::kMagicka:
				return "Magicka";
			case Reason::kPowerUsed:
				return "PowerUsed";
			case Reason::kRangedUnderWater:
				return "RangedUnderWater";
			case Reason::kMultipleCast:
				return "MultipleCast";
			case Reason::kItemCharge:
				return "ItemCharge";
			case Reason::kCastWhileShouting:
				return "CastWhileShouting";
			case Reason::kShoutWhileCasting:
				return "ShoutWhileCasting";
			case Reason::kShoutWhileRecovering:
				return "ShoutWhileRecovering";
			default:
				return "Other";
			}
		}

		RE::SpellItem* AsTrackedPower(RE::MagicItem* a_spell)
		{
			auto* spell = a_spell ? a_spell->As<RE::SpellItem>() : nullptr;
			return IsTrackedPower(spell) ? spell : nullptr;
		}

		bool IsPlayerCaster(RE::MagicCaster* a_caster)
		{
			auto* actor = a_caster ? a_caster->GetCasterAsActor() : nullptr;
			return actor && actor->IsPlayerRef();
		}

		// Shared gate logic: the spent set overrides the engine's 24-hour answer.
		bool Decide(const char* a_where, RE::SpellItem* a_spell, bool a_allowed, Reason* a_reason)
		{
			const bool spent = PowerState::Get().IsSpent(a_spell->GetFormID());

			logger::debug("[{}] {:08X} ({}): engine {} (reason {}), spent={}",
				a_where, a_spell->GetFormID(), a_spell->GetName(),
				a_allowed ? "allowed" : "refused", ReasonName(a_reason), spent);

			// The engine's 24-hour timer says "used", but no long rest is needed: allow it.
			if (!a_allowed && a_reason && *a_reason == Reason::kPowerUsed && !spent) {
				logger::debug("[{}] {:08X}: override -> allow", a_where, a_spell->GetFormID());
				*a_reason = Reason::kOK;
				return true;
			}

			// The engine would allow it, but the power is spent until a long rest: refuse.
			if (a_allowed && spent) {
				logger::debug("[{}] {:08X}: override -> refuse", a_where, a_spell->GetFormID());
				if (a_reason) {
					*a_reason = Reason::kPowerUsed;
				}
				return false;
			}

			return a_allowed;
		}

		// PlayerCharacter::CheckCast(MagicItem*, bool, CannotCastReason*) - vtable index 0x110.
		struct PlayerCheckCast
		{
			static bool thunk(RE::PlayerCharacter* a_this, RE::MagicItem* a_spell, bool a_dualCast, Reason* a_reason)
			{
				const bool allowed = func(a_this, a_spell, a_dualCast, a_reason);
				auto*      power = AsTrackedPower(a_spell);
				return power ? Decide("Player::CheckCast", power, allowed, a_reason) : allowed;
			}

			static inline decltype(&thunk) func{ nullptr };
		};

		// ActorMagicCaster::CheckCast(MagicItem*, bool, float*, CannotCastReason*, bool) - vtable index 0x0A.
		// Most likely where the engine asks "is this power still on the cast-power list?".
		struct CasterCheckCast
		{
			static bool thunk(RE::ActorMagicCaster* a_this, RE::MagicItem* a_spell, bool a_dualCast,
				float* a_effectStrength, Reason* a_reason, bool a_useBaseValueForCost)
			{
				const bool allowed = func(a_this, a_spell, a_dualCast, a_effectStrength, a_reason, a_useBaseValueForCost);
				if (!IsPlayerCaster(a_this)) {
					return allowed;
				}
				auto* power = AsTrackedPower(a_spell);
				return power ? Decide("Caster::CheckCast", power, allowed, a_reason) : allowed;
			}

			static inline decltype(&thunk) func{ nullptr };
		};

		// ActorMagicCaster::SpellCast(bool doCast, uint32, MagicItem*) - vtable index 0x09.
		// Marks a power spent only when the cast really happens (doCast == true).
		// TESSpellCastEvent also fires for refused attempts, so it can't be used for this.
		struct CasterSpellCast
		{
			static void thunk(RE::ActorMagicCaster* a_this, bool a_doCast, std::uint32_t a_arg2, RE::MagicItem* a_spell)
			{
				func(a_this, a_doCast, a_arg2, a_spell);

				if (!IsPlayerCaster(a_this)) {
					return;
				}
				if (auto* power = AsTrackedPower(a_spell)) {
					logger::debug("[Caster::SpellCast] {:08X} ({}): doCast={}, arg2={}",
						power->GetFormID(), power->GetName(), a_doCast, a_arg2);
					if (a_doCast) {
						PowerState::Get().MarkSpent(power->GetFormID());
					}
				}
			}

			static inline decltype(&thunk) func{ nullptr };
		};

		template <class Hook>
		void WriteVfunc(REL::VariantID a_vtable, std::size_t a_index, const char* a_name)
		{
			REL::Relocation<std::uintptr_t> vtbl{ a_vtable };
			Hook::func = reinterpret_cast<decltype(Hook::func)>(vtbl.write_vfunc(a_index, &Hook::thunk));
			logger::info("Installed {} hook", a_name);
		}
	}

	void Install()
	{
		WriteVfunc<PlayerCheckCast>(RE::VTABLE_PlayerCharacter[0], 0x110, "PlayerCharacter::CheckCast");
		WriteVfunc<CasterCheckCast>(RE::VTABLE_ActorMagicCaster[0], 0x0A, "ActorMagicCaster::CheckCast");
		WriteVfunc<CasterSpellCast>(RE::VTABLE_ActorMagicCaster[0], 0x09, "ActorMagicCaster::SpellCast");
	}
}
