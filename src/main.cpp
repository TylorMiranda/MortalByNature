#include "Config.h"
#include "Hooks.h"
#include "Policy.h"

namespace
{
	bool installed = false;

	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		switch (a_message->type) {
		case SKSE::MessagingInterface::kPostLoad:
			// All SKSE plugins are loaded by now, so conflicting ones can be detected.
			installed = MBN::Hooks::Install();
			break;
		case SKSE::MessagingInterface::kDataLoaded:
			if (installed) {
				MBN::Policy::ResolveForms();
			}
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse, { .logName = "MortalByNature", .trampoline = true, .trampolineSize = 64 });

	REX::INFO("Mortal by Nature, runtime {}{}", REL::Module::get().version().string(), REL::Module::IsVR() ? " (VR)" : "");

	auto& config = MBN::Config::Get();
	config.Load();
	if (config.enabled) {
		SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	}
	return true;
}
