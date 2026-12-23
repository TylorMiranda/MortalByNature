#pragma once

// Pure byte-level code. No Windows or CommonLib dependency, so it is unit tested natively (tests/).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace MBN::Core
{
	// TESObjectREFR::IsChild is virtual slot 0x5E on SE, AE and VR. 0x5E * 8 = 0x2F0.
	inline constexpr std::size_t kIsChildSlot = 0x5E;

	// call qword ptr [rax+2F0h]
	inline constexpr std::array<std::uint8_t, 6> kCallIsChild{ 0xFF, 0x90, 0xF0, 0x02, 0x00, 0x00 };

	template <class T>
	[[nodiscard]] T Read(const std::uint8_t* a_ptr) noexcept
	{
		T value;
		std::memcpy(&value, a_ptr, sizeof(T));
		return value;
	}

	struct FunctionTable
	{
		const std::uint8_t* data{ nullptr };
		std::size_t         count{ 0 };
	};

	// Reads the exception directory (.pdata) of a mapped PE32+ image.
	[[nodiscard]] inline std::optional<FunctionTable> GetFunctionTable(const std::uint8_t* a_image) noexcept
	{
		if (Read<std::uint16_t>(a_image) != 0x5A4D) {
			return std::nullopt;
		}
		const auto* nt = a_image + Read<std::uint32_t>(a_image + 0x3C);
		const auto* opt = nt + 0x18;
		if (Read<std::uint32_t>(nt) != 0x00004550 || Read<std::uint16_t>(opt) != 0x020B || Read<std::uint32_t>(opt + 0x6C) < 4) {
			return std::nullopt;
		}
		const auto rva = Read<std::uint32_t>(opt + 0x70 + 3 * 8);
		const auto size = Read<std::uint32_t>(opt + 0x74 + 3 * 8);
		if (!rva || size < 12) {
			return std::nullopt;
		}
		return FunctionTable{ a_image + rva, size / 12 };
	}

	// Start RVA of the function an unwind entry belongs to, following chained unwind info.
	[[nodiscard]] inline std::uint32_t RootOf(const std::uint8_t* a_image, const std::uint8_t* a_entry) noexcept
	{
		for (int depth = 0; depth < 32; ++depth) {
			const auto  unwindRVA = Read<std::uint32_t>(a_entry + 8);
			const auto* unwind = a_image + (unwindRVA & ~1u);
			if (unwindRVA & 1u) {
				a_entry = unwind;
				continue;
			}
			constexpr std::uint8_t kChainInfo = 0x4;
			if (((unwind[0] >> 3) & kChainInfo) == 0) {
				break;
			}
			a_entry = unwind + 4 + ((unwind[2] + 1u) & ~1u) * 2;
		}
		return Read<std::uint32_t>(a_entry);
	}

	// Size of the contiguous function that starts exactly at a_rva.
	// Empty if no function starts there, which means the address ID did not resolve to what we expect.
	[[nodiscard]] inline std::optional<std::uint32_t> GetFunctionSize(const std::uint8_t* a_image, FunctionTable a_table, std::uint32_t a_rva) noexcept
	{
		std::size_t lo = 0;
		std::size_t hi = a_table.count;
		while (lo < hi) {
			const auto mid = lo + (hi - lo) / 2;
			if (Read<std::uint32_t>(a_table.data + mid * 12) < a_rva) {
				lo = mid + 1;
			} else {
				hi = mid;
			}
		}
		if (lo >= a_table.count || Read<std::uint32_t>(a_table.data + lo * 12) != a_rva) {
			return std::nullopt;
		}
		auto end = Read<std::uint32_t>(a_table.data + lo * 12 + 4);
		for (++lo; lo < a_table.count; ++lo) {
			const auto* entry = a_table.data + lo * 12;
			if (Read<std::uint32_t>(entry) != end || RootOf(a_image, entry) != a_rva) {
				break;
			}
			end = Read<std::uint32_t>(entry + 4);
		}
		return end - a_rva;
	}

	enum class SiteStatus
	{
		kExpected,   // bytes match at the published offset
		kRelocated,  // published offset missed, exactly one match elsewhere in the function
		kNotFound,
		kAmbiguous
	};

	[[nodiscard]] constexpr std::string_view ToString(SiteStatus a_status) noexcept
	{
		switch (a_status) {
		case SiteStatus::kExpected:
			return "expected offset";
		case SiteStatus::kRelocated:
			return "relocated";
		case SiteStatus::kNotFound:
			return "not found";
		default:
			return "ambiguous";
		}
	}

	struct SiteMatch
	{
		SiteStatus               status{ SiteStatus::kNotFound };
		std::size_t              offset{ 0 };
		std::vector<std::size_t> candidates;

		[[nodiscard]] bool Usable() const noexcept { return status == SiteStatus::kExpected || status == SiteStatus::kRelocated; }
	};

	[[nodiscard]] inline SiteMatch FindIsChildCall(std::span<const std::uint8_t> a_function, std::size_t a_expected)
	{
		SiteMatch  result;
		const auto matches = [&](std::size_t a_offset) {
			return a_offset + kCallIsChild.size() <= a_function.size() &&
			       std::equal(kCallIsChild.begin(), kCallIsChild.end(), a_function.begin() + a_offset);
		};

		for (std::size_t i = 0; i + kCallIsChild.size() <= a_function.size(); ++i) {
			// A REX prefix would make this a different instruction (e.g. call [r8+2F0h]).
			if (matches(i) && (i == 0 || (a_function[i - 1] & 0xF0) != 0x40)) {
				result.candidates.push_back(i);
			}
		}

		if (matches(a_expected)) {
			result.status = SiteStatus::kExpected;
			result.offset = a_expected;
		} else if (result.candidates.size() == 1) {
			result.status = SiteStatus::kRelocated;
			result.offset = result.candidates.front();
		} else if (!result.candidates.empty()) {
			result.status = SiteStatus::kAmbiguous;
		}
		return result;
	}

	struct VTableInfo
	{
		std::uint32_t    subobjectOffset{ 0 };
		std::string_view typeName;
	};

	// Reads the MSVC RTTI complete object locator stored in front of a vtable.
	// a_isReadable(rva, size) must confirm the range is inside the mapped image.
	template <class Readable>
	[[nodiscard]] std::optional<VTableInfo> DescribeVTable(const std::uint8_t* a_image, const std::uint8_t* a_vtable, Readable a_isReadable)
	{
		const auto locator = Read<std::uint64_t>(a_vtable - 8);
		const auto base = reinterpret_cast<std::uint64_t>(a_image);
		if (locator < base || !a_isReadable(locator - base, 0x18)) {
			return std::nullopt;
		}
		const auto* col = a_image + (locator - base);
		const auto  self = Read<std::uint32_t>(col + 0x14);
		const auto  type = Read<std::uint32_t>(col + 0x0C);
		if (Read<std::uint32_t>(col) != 1 || self != locator - base || !a_isReadable(type, 0x50)) {
			return std::nullopt;
		}
		const auto* name = reinterpret_cast<const char*>(a_image + type + 0x10);
		const auto  length = static_cast<std::size_t>(std::find(name, name + 0x40, '\0') - name);
		return VTableInfo{ Read<std::uint32_t>(col + 4), std::string_view{ name, length } };
	}
}
