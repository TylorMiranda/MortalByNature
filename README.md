# Mortal by Nature

SKSE plugin that lets child NPCs be harmed and die under ordinary game rules while they remain children in every other respect.

**Status: 0.1.0, compiles with MSVC, not yet tested in game.** See [docs/TESTING.md](docs/TESTING.md).

## What it does

The engine refuses to hurt or kill anyone whose race has the Child flag. It does this by calling `IsChild()` inside a handful of damage and death functions. This plugin redirects only those calls. For each one it decides, per actor, whether the child classification should block the damage.

The race flag, the race record and `IsChild()` are never changed. Dialogue, animations, furniture, packages, adoption and conditions all get the same answer as before. Nothing is written to the save, and there is no ESP, no Papyrus script and no polling.

Children do not become fighters. The engine's block on child combat is left alone.

## Who stays immune by default

- Children flagged Invulnerable or Essential, by record or by quest alias
- Aventus Aretino, Babette, Fjotra and Nelkir, until their quests are completed or failed
- Anyone listed in the INI

Protected children follow the normal Protected rules. All of this is set in `SKSE/Plugins/MortalByNature.ini`.

## Requirements

- SKSE for your runtime
- Address Library for SKSE Plugins, or VR Address Library on VR

Do not use it with Slayable Offspring SKSE. Both patch the same code, and this plugin turns itself off if it finds it.

## Safety

Every patch site is checked at startup before anything is written. If a core site does not match, nothing is patched and the log says why. `bDryRun = 1` runs the checks and changes nothing.

Log: `Documents/My Games/Skyrim Special Edition/SKSE/MortalByNature.log`

## Build

```
git clone --recursive <this repo>
xmake config -m releasedbg
xmake build MortalByNature
```

GitHub Actions builds each push to `main` and publishes `MortalByNature.zip`, which MO2 and Vortex install directly.

Core tests run on any platform:

```
g++ -std=c++23 tests/test_core.cpp -o test_core && ./test_core
```

## License and credits

GPL-3.0. The list of engine functions and their SE/AE addresses comes from [Slayable Offspring SKSE](https://github.com/powerof3/SlayableOffspringSKSE) by powerofthree (GPL-3.0). Built on [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG).
