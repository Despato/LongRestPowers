#pragma once

namespace Hooks
{
	// Installs the vtable hooks: PlayerCharacter::CheckCast, ActorMagicCaster::CheckCast
	// and ActorMagicCaster::SpellCast. Safe to call at plugin load.
	void Install();
}
