# Testing

Nothing here has been run in game yet. Do not mark a row as passed without a log.

## Done

| Check | Result |
|---|---|
| Native tests: site search, function bounds, vtable identification, INI parser, shipped INI | Pass |
| Plugin source type-checked against CommonLibSSE-NG 22.3.0 headers with clang | No errors in plugin files. The headers themselves report layout errors under a non-MSVC compiler, so this does not replace a real build |
| MSVC build on GitHub Actions, commit eddd590 | Pass |

## Runtime matrix

Start with `bDryRun = 1` and keep the log.

| Runtime | Address data checked | Dry run | In game |
|---|---|---|---|
| SE 1.5.97 | Yes | | |
| AE 1.6.353 | Yes | | |
| AE 1.6.640 | No table available | | |
| AE 1.6.659 GOG | No table available | | |
| AE 1.6.1130 | No table available | | |
| AE 1.6.1170 | Yes | | |
| AE 1.6.1179 GOG | No table available | | |
| 1.7.99, 1.7.104 | Yes | | |
| VR 1.4.15 | Core and bash. Traps and scripted damage are not available | | |

## Mortality

Set `bLogDecisions = 1` and use a throwaway save.

1. Melee, bow, spell, fire, shout, bash, trap, fall, drowning.
2. Damage from an NPC, a creature and a dragon.
3. `kill` from the console.
4. A Protected child damaged by an NPC, then by the player.
5. An Essential child, and one made Essential by a quest alias.
6. Aventus before and after Innocence Lost.
7. Save, reload and change cell after a death.

## Must stay the same as without the mod

1. `GetIsRace` and `IsChild` conditions, and the Papyrus `IsChild()` result.
2. Greeting, dialogue, games of tag, sitting in child chairs, sleeping in child beds.
3. Adopt a child, then gifts, chores and moving house.
4. Children flee and do not draw weapons or start combat.
5. Crafting stations stay unusable by children.
6. Crime and bounty for assault and murder.
7. A modded child race, such as RS Children Overhaul or TK Children.
