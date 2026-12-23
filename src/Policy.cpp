#include "Policy.h"

#include "Config.h"

namespace MBN::Policy
{
	namespace
	{
		struct Guard
		{
			const RE::TESForm*  npc;
			const RE::TESQuest* quest;
		};

		std::atomic_bool                 ready{ false };
		std::vector<Guard>               questGuards;
		std::vector<const RE::TESQuest*> aliasGuards;
		std::vector<const RE::TESForm*>  exclusions;

		std::string_view SiteName(Site a_site)
		{
			constexpr std::array names{ "CanBeKilledBy"sv, "Kill"sv, "IsInvulnerable"sv, "Trap"sv, "Bash"sv, "ScriptedDamage"sv };
			return names[static_cast<std::size_t>(a_site)];
		}

		bool IsOver(const RE::TESQuest* a_quest)
		{
			return a_quest->data.flags.any(RE::QuestFlag::kCompleted, RE::QuestFlag::kFailed);
		}

		bool HoldsGuardedAlias(const RE::Character* a_child)
		{
			if (aliasGuards.empty()) {
				return false;
			}
			const auto* aliases = a_child->extraList.GetByType<RE::ExtraAliasInstanceArray>();
			if (!aliases) {
				return false;
			}
			const RE::BSReadLockGuard lock{ aliases->lock };
			for (const auto* instance : aliases->aliases) {
				if (instance && instance->quest && std::ranges::find(aliasGuards, instance->quest) != aliasGuards.end() &&
					!IsOver(instance->quest)) {
					return true;
				}
			}
			return false;
		}

		// Empty means mortal, otherwise the reason the child keeps vanilla immunity.
		std::string_view ReasonForImmunity(const RE::Character* a_child)
		{
			const auto& config = Config::Get();
			const auto* base = a_child->GetActorBase();
			if (!ready.load(std::memory_order_acquire) || !base) {
				return "not ready"sv;
			}
			if (base->IsInvulnerable()) {
				return "flagged Invulnerable"sv;
			}
			// The reference carries quest alias assignments, the base carries the record flag.
			if (config.essentialImmune && (a_child->IsEssential() || base->IsEssential())) {
				return "Essential"sv;
			}
			if (config.protectedImmune && (a_child->IsProtected() || base->IsProtected())) {
				return "Protected"sv;
			}
			for (const auto* form : exclusions) {
				if (form == base || form == a_child || form == a_child->GetRace()) {
					return "excluded in INI"sv;
				}
			}
			for (const auto& guard : questGuards) {
				if ((guard.npc == base || guard.npc == a_child) && !IsOver(guard.quest)) {
					return "quest guard"sv;
				}
			}
			if (HoldsGuardedAlias(a_child)) {
				return "quest alias guard"sv;
			}
			return {};
		}

		// Logs each actor/site pair once per change, so frequent checks cannot flood the log.
		void LogDecision(const RE::Character* a_child, Site a_site, std::string_view a_reason)
		{
			static std::mutex                                          lock;
			static std::unordered_map<std::uint64_t, std::string_view> seen;

			const auto key = (static_cast<std::uint64_t>(a_child->GetFormID()) << 8) | static_cast<std::uint8_t>(a_site);
			{
				const std::scoped_lock guard{ lock };
				const auto [it, added] = seen.try_emplace(key, a_reason);
				if (!added && it->second == a_reason) {
					return;
				}
				it->second = a_reason;
			}
			REX::INFO("[{}] {:08X} '{}': {}", SiteName(a_site), a_child->GetFormID(), a_child->GetName(),
				a_reason.empty() ? "mortal"sv : a_reason);
		}
	}

	void ResolveForms()
	{
		const auto& config = Config::Get();
		auto*       data = RE::TESDataHandler::GetSingleton();
		if (!data) {
			REX::ERROR("No data handler. Children keep vanilla immunity.");
			return;
		}

		for (const auto& entry : config.exclusions) {
			if (const auto* form = data->LookupForm(entry.localID, entry.plugin)) {
				exclusions.push_back(form);
			} else {
				REX::WARN("[Exclusions] {:X}~{} not found", entry.localID, entry.plugin);
			}
		}
		for (const auto& entry : config.questGuards) {
			const auto* npc = data->LookupForm(entry.npc.localID, entry.npc.plugin);
			const auto* quest = RE::TESForm::LookupByEditorID<RE::TESQuest>(entry.quest);
			if (npc && quest) {
				questGuards.push_back({ npc, quest });
				REX::INFO("Quest guard: {:08X} '{}' until {} ends", npc->GetFormID(), npc->GetName(), entry.quest);
			} else if (npc) {
				// Unknown quest: keep this NPC immune rather than risk breaking it.
				exclusions.push_back(npc);
				REX::WARN("[QuestGuards] quest '{}' not found, {:08X} stays immune", entry.quest, npc->GetFormID());
			} else {
				REX::WARN("[QuestGuards] {:X}~{} not found", entry.npc.localID, entry.npc.plugin);
			}
		}
		for (const auto& name : config.aliasGuards) {
			if (const auto* quest = RE::TESForm::LookupByEditorID<RE::TESQuest>(name)) {
				aliasGuards.push_back(quest);
			} else {
				REX::WARN("[AliasGuards] quest '{}' not found", name);
			}
		}
		ready.store(true, std::memory_order_release);
	}

	bool IsMortal(const RE::Character* a_child, Site a_site)
	{
		const auto reason = ReasonForImmunity(a_child);
		if (Config::Get().logDecisions) {
			LogDecision(a_child, a_site, reason);
		}
		return reason.empty();
	}
}
