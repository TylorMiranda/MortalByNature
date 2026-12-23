// Which engine functions hold the hardcoded child checks, and the SE/AE address IDs and offsets
// below, come from Slayable Offspring SKSE by powerofthree (GPL-3.0):
// https://github.com/powerof3/SlayableOffspringSKSE
// The validation, relocation and per-actor policy are this project's own.

#include "Hooks.h"

#include "Config.h"
#include "Core/PatchSite.h"
#include "Policy.h"

namespace MBN::Hooks
{
	namespace
	{
		using Policy::Site;

		std::uintptr_t characterVTable{ 0 };
		std::ptrdiff_t magicTargetOffset{ 0 };

		// Replaces one "call [rax+2F0h]" (IsChild). Extra register arguments are forwarded, and
		// anything that is not a Character gets its own virtual call back untouched.
		template <Site S>
		std::uint64_t IsChildThunk(RE::Character* a_this, std::uint64_t a_2, std::uint64_t a_3, std::uint64_t a_4)
		{
			using func_t = std::uint64_t (*)(void*, std::uint64_t, std::uint64_t, std::uint64_t);

			const auto vtable = *reinterpret_cast<const std::uintptr_t*>(a_this);
			const auto original = reinterpret_cast<const func_t*>(vtable)[Core::kIsChildSlot];
			const auto result = original(a_this, a_2, a_3, a_4);
			if (vtable != characterVTable || (result & 0xFF) == 0) {
				return result;
			}
			return Policy::IsMortal(a_this, S) ? 0 : result;
		}

		// Character's MagicTarget::IsInvulnerable.
		struct IsInvulnerable
		{
			static bool Thunk(RE::MagicTarget* a_this)
			{
				if (!func(a_this)) {
					return false;
				}
				const auto* actor = reinterpret_cast<const RE::Character*>(reinterpret_cast<std::uintptr_t>(a_this) - magicTargetOffset);
				if (*reinterpret_cast<const std::uintptr_t*>(actor) != characterVTable || !actor->IsChild()) {
					return true;
				}
				return !Policy::IsMortal(actor, Site::kInvulnerable);
			}

			using func_t = bool (*)(RE::MagicTarget*);
			static inline func_t         func{ nullptr };
			static constexpr std::size_t kSlot = 0x04;
		};

		struct Patch
		{
			std::string_view name;
			std::uint64_t    seID;
			std::uint64_t    aeID;
			std::size_t      seOffset;
			std::size_t      aeOffset;
			bool             mappedInVR;  // present in the VR address database
			bool             core;
			bool             wanted;
			std::uintptr_t   thunk;
			std::uintptr_t   address{ 0 };
		};

		std::uintptr_t ImageBase() { return REL::Module::get().base(); }

		bool ResolveSite(Patch& a_patch, const Core::FunctionTable& a_table)
		{
			const bool isAE = REL::Module::IsAE();
			if (REL::Module::IsVR() && !a_patch.mappedInVR) {
				REX::WARN("{}: no VR address mapping exists, skipped", a_patch.name);
				return false;
			}

			const auto  id = isAE ? a_patch.aeID : a_patch.seID;
			const auto  expected = isAE ? a_patch.aeOffset : a_patch.seOffset;
			const auto  start = REL::ID(id).address();
			const auto  rva = static_cast<std::uint32_t>(start - ImageBase());
			const auto* image = reinterpret_cast<const std::uint8_t*>(ImageBase());
			const auto  size = Core::GetFunctionSize(image, a_table, rva);
			if (!size) {
				REX::ERROR("{}: ID {} resolved to {:X}, which is not the start of a function", a_patch.name, id, rva);
				return false;
			}

			const std::span bytes{ reinterpret_cast<const std::uint8_t*>(start), *size };
			const auto      match = Core::FindIsChildCall(bytes, expected);
			REX::INFO("{}: ID {} at {:X}, size {:X}, {} child check(s), {} +{:X} (published +{:X})",
				a_patch.name, id, rva, *size, match.candidates.size(), Core::ToString(match.status), match.offset, expected);
			for (const auto offset : match.candidates) {
				REX::DEBUG("    candidate +{:X}", offset);
			}
			if (!match.Usable()) {
				REX::ERROR("{}: site did not validate. Another mod may already patch it, or this runtime differs.", a_patch.name);
				return false;
			}
			a_patch.address = start + match.offset;
			return true;
		}

		bool ResolveVTables()
		{
			const auto  base = ImageBase();
			const auto* image = reinterpret_cast<const std::uint8_t*>(base);
			const auto  imageSize = Core::Read<std::uint32_t>(image + Core::Read<std::uint32_t>(image + 0x3C) + 0x18 + 0x38);
			const auto  readable = [&](std::uint64_t a_rva, std::size_t a_size) { return a_rva + a_size <= imageSize; };

			const auto primary = RE::VTABLE_Character[0].address();
			const auto magicTarget = RE::VTABLE_Character[4].address();
			const auto first = Core::DescribeVTable(image, reinterpret_cast<const std::uint8_t*>(primary), readable);
			const auto fifth = Core::DescribeVTable(image, reinterpret_cast<const std::uint8_t*>(magicTarget), readable);

			// The actor layout grew by 8 bytes in 1.6.629. SE, early AE and VR keep the older one.
			const auto expected = REL::Module::get().version() >= SKSE::RUNTIME_SSE_1_6_629 && !REL::Module::IsVR() ? 0xA0u : 0x98u;
			if (!first || first->typeName != ".?AVCharacter@@"sv || first->subobjectOffset != 0 ||
				!fifth || fifth->typeName != ".?AVCharacter@@"sv || fifth->subobjectOffset != expected) {
				REX::ERROR("Character vtables did not validate (MagicTarget offset {:X}, expected {:X})",
					fifth ? fifth->subobjectOffset : 0, expected);
				return false;
			}
			characterVTable = primary;
			magicTargetOffset = fifth->subobjectOffset;
			REX::INFO("Character vtable at {:X}, MagicTarget vtable at {:X}, offset {:X}", primary - base, magicTarget - base, magicTargetOffset);
			return true;
		}
	}

	bool Install()
	{
		const auto& config = Config::Get();

		if (REX::W32::GetModuleHandleW(L"po3_SlayableOffspring.dll")) {
			REX::ERROR("Slayable Offspring SKSE is loaded and patches the same code. Use one or the other. Nothing installed.");
			return false;
		}

		const auto table = Core::GetFunctionTable(reinterpret_cast<const std::uint8_t*>(ImageBase()));
		if (!table) {
			REX::ERROR("Could not read the executable's function table. Nothing installed.");
			return false;
		}

		const auto thunk = [](auto* a_func) { return reinterpret_cast<std::uintptr_t>(a_func); };
		std::array patches{
			Patch{ "Actor::CanBeKilledBy", 36247, 37229, 0x32, 0x32, true, true, true, thunk(&IsChildThunk<Site::kCanBeKilledBy>) },
			Patch{ "Actor::Kill", 36872, 37896, 0x87, 0x8F, true, true, true, thunk(&IsChildThunk<Site::kKill>) },
			Patch{ "Trap trigger", 43026, 44217, 0x164, 0x165, false, false, config.traps, thunk(&IsChildThunk<Site::kTrap>) },
			Patch{ "Bash", 37673, 38627, 0x220, 0x22F, true, false, config.bash, thunk(&IsChildThunk<Site::kBash>) },
			Patch{ "Scripted damage", 53860, 54660, 0x97, 0x97, false, false, config.scriptedDamage, thunk(&IsChildThunk<Site::kScriptedDamage>) },
		};

		bool coreValid = ResolveVTables();
		for (auto& patch : patches) {
			if (patch.wanted && !ResolveSite(patch, *table) && patch.core) {
				coreValid = false;
			}
		}
		if (!coreValid) {
			REX::ERROR("Core validation failed. Nothing was patched, children keep vanilla immunity.");
			return false;
		}
		if (config.dryRun) {
			REX::INFO("Dry run: validation passed, nothing was patched.");
			return false;
		}

		auto& trampoline = SKSE::GetTrampoline();
		for (const auto& patch : patches) {
			if (patch.address) {
				// Same length as the original instruction: call qword ptr [rip+disp32]
				trampoline.write_call<6>(patch.address, patch.thunk);
				REX::INFO("{}: patched", patch.name);
			}
		}

		REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_Character[4] };
		// Fill in the original before the slot goes live.
		IsInvulnerable::func = reinterpret_cast<IsInvulnerable::func_t>(
			reinterpret_cast<const std::uintptr_t*>(vtable.address())[IsInvulnerable::kSlot]);
		vtable.write_vfunc(IsInvulnerable::kSlot, reinterpret_cast<std::uintptr_t>(&IsInvulnerable::Thunk));
		REX::INFO("Character IsInvulnerable: hooked");
		return true;
	}
}
