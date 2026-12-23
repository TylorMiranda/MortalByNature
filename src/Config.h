#pragma once

#include "Core/Ini.h"

namespace MBN
{
	struct Config
	{
		struct QuestGuard
		{
			Core::FormSpec npc;
			std::string    quest;  // editor ID
		};

		bool enabled{ true };
		bool dryRun{ false };
		bool logDecisions{ false };

		bool traps{ true };
		bool bash{ true };
		bool scriptedDamage{ true };

		bool essentialImmune{ true };
		bool protectedImmune{ false };

		std::vector<QuestGuard>     questGuards;
		std::vector<std::string>    aliasGuards;  // quest editor IDs
		std::vector<Core::FormSpec> exclusions;

		void Load();

		[[nodiscard]] static Config& Get()
		{
			static Config instance;
			return instance;
		}
	};
}
