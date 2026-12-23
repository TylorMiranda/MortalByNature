#pragma once

namespace MBN::Policy
{
	enum class Site : std::uint8_t
	{
		kCanBeKilledBy,
		kKill,
		kInvulnerable,
		kTrap,
		kBash,
		kScriptedDamage
	};

	// Resolves configured forms and quests. Until this has run, every child keeps vanilla immunity.
	void ResolveForms();

	// Whether the engine should ignore the child classification for this one mortality check.
	// Never changes the actor, its race, or what IsChild() returns anywhere else.
	[[nodiscard]] bool IsMortal(const RE::Character* a_child, Site a_site);
}
