# Engine notes

## Patch sites

Each site is one 6-byte instruction, `FF 90 F0 02 00 00` (`call [rax+2F0h]`), a virtual call to `IsChild` (slot 0x5E). It is replaced by a call of the same length to a function in this plugin.

| Site | SE ID | SE offset | AE ID | AE offset | VR mapping | Role |
|---|---|---|---|---|---|---|
| Actor::CanBeKilledBy | 36247 | 0x32 | 37229 | 0x32 | Yes, marked bit-identical to SE | Core |
| Actor::Kill | 36872 | 0x87 | 37896 | 0x8F | Yes, manually entered | Core |
| Character IsInvulnerable (vtable 4, slot 4) | 261401 | | 207894 | | Yes | Core |
| Bash | 37673 | 0x220 | 38627 | 0x22F | Yes, marked bit-identical to SE | Optional |
| Trap trigger | 43026 | 0x164 | 44217 | 0x165 | None | Optional |
| Papyrus DamageActorValue | 53860 | 0x97 | 54660 | 0x97 | None | Optional |

Sources:

- IDs, offsets and roles: Slayable Offspring SKSE source, commit c11eb20 (GPL-3.0)
- VR mappings: `database.csv` in alandtse/skyrim_vr_address_library
- Vtable IDs and layouts: CommonLibSSE-NG 22.3.0, commit 67a9b37

### What was checked

All six IDs exist in the published address tables for 1.5.97, 1.6.318, 1.6.353, 1.6.1170, 1.7.99 and 1.7.104. Across the AE tables, the gap from each function to the next known address is the same in every version. That is consistent with the functions not having changed, but it is not proof. The instruction bytes have not been read from any game executable during development. The plugin reads them itself at startup.

### Deliberately not patched

Slayable Offspring also patches two sites that have nothing to do with mortality, so they are left as they are:

- Blood decals on skin
- Recovering arrows from the body

Savage Offspring removes the block on child combat. This plugin does not.

## Startup validation

1. The address ID must resolve to the exact start of a function in the executable's `.pdata` table.
2. The instruction must be at the published offset. If it is not, the function is searched, and one unique match is accepted. No match, or several, fails.
3. The Character vtables are identified by their RTTI type name, and the MagicTarget offset must be 0x98 (before 1.6.629, and VR) or 0xA0 (1.6.629 and later).
4. If any core check fails, nothing is written. An optional site that fails is skipped.

At run time the replacement function confirms the object is a Character. Anything else gets its original call back.

## Known limits

- `IsInvulnerable` gives one yes/no answer. If the engine returns true for a child for a reason other than the child check or the Invulnerable flag, this plugin cannot tell the difference and allows the damage.
- Bleedout on a child skeleton is unverified. That is why Essential children keep vanilla immunity by default. Protected children can reach bleedout.
- Babette's guard lasts until DB11 ends. If the player destroys the Dark Brotherhood, DB11 may never complete and she stays immune.
- Vanilla quests outside the four guarded ones were written on the assumption that children cannot die. A death may leave a quest or an adoption alias pointing at a dead child. Use `[QuestGuards]`, `[AliasGuards]` or `[Exclusions]` for any that matter.

## Why an independent implementation

Slayable Offspring swaps in a different virtual function that happens to return false. That gives no way to make an exception for one actor, does not check the bytes before writing, and uses a slot number that is not the same on VR. It also overrides the Invulnerable flag on children. Per-actor rules needed a different patch, so this is separate code that reuses its published addresses under the GPL.

Savage Offspring and Immersive Children were reviewed from their Nexus pages only. Both ask for permission before AI-assisted modification or forks, and no code or assets from either are used.

## Skyrim LE 1.9.32

Not supported by this code. LE is 32-bit with a different calling convention, vtable slot size and SKSE, and CommonLibSSE-NG does not target it. It would need a separate plugin with addresses found from scratch. No LE addresses have been researched.
