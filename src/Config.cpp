#include "Config.h"

namespace MBN
{
	void Config::Load()
	{
		constexpr auto kPath = "Data/SKSE/Plugins/MortalByNature.ini";

		std::ifstream file{ kPath };
		if (!file) {
			// Without the file there are no quest guards, so do not make anyone mortal.
			enabled = false;
			REX::ERROR("{} is missing. The plugin stays inactive; reinstall the mod.", kPath);
			return;
		}

		Core::Ini ini;
		ini.Load(file);

		enabled = ini.GetBool("General", "bEnabled", enabled);
		dryRun = ini.GetBool("Diagnostics", "bDryRun", dryRun);
		logDecisions = ini.GetBool("Diagnostics", "bLogDecisions", logDecisions);
		traps = ini.GetBool("DamageSources", "bTraps", traps);
		bash = ini.GetBool("DamageSources", "bBash", bash);
		scriptedDamage = ini.GetBool("DamageSources", "bScriptedDamage", scriptedDamage);
		essentialImmune = ini.GetBool("Protection", "bEssentialStaysImmune", essentialImmune);
		protectedImmune = ini.GetBool("Protection", "bProtectedStaysImmune", protectedImmune);

		for (const auto& entry : ini.Section("QuestGuards")) {
			auto npc = Core::ParseFormSpec(entry.key);
			if (npc && !entry.value.empty()) {
				questGuards.push_back({ std::move(*npc), entry.value });
			} else {
				REX::WARN("[QuestGuards] ignored: '{} = {}'", entry.key, entry.value);
			}
		}
		for (const auto& entry : ini.Section("AliasGuards")) {
			aliasGuards.push_back(entry.key);
		}
		for (const auto& entry : ini.Section("Exclusions")) {
			if (auto form = Core::ParseFormSpec(entry.key)) {
				exclusions.push_back(std::move(*form));
			} else {
				REX::WARN("[Exclusions] ignored: '{}'", entry.key);
			}
		}

		REX::INFO("Config: enabled={} dryRun={} traps={} bash={} scripted={} essentialImmune={} protectedImmune={} questGuards={} aliasGuards={} exclusions={}",
			enabled, dryRun, traps, bash, scriptedDamage, essentialImmune, protectedImmune,
			questGuards.size(), aliasGuards.size(), exclusions.size());
	}
}
