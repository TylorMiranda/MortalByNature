// Native tests for the code that decides whether and where to patch.
#include "../src/Core/Ini.h"
#include "../src/Core/PatchSite.h"

#include <cstdio>
#include <fstream>
#include <sstream>

using namespace MBN::Core;

static int failures = 0;
#define CHECK(x) \
	do { if (!(x)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

template <class T>
static void Put(std::vector<std::uint8_t>& a_image, std::size_t a_at, T a_value) { std::memcpy(a_image.data() + a_at, &a_value, sizeof(T)); }

static std::vector<std::uint8_t> Code(std::size_t a_size, std::initializer_list<std::size_t> a_calls)
{
	std::vector<std::uint8_t> code(a_size, 0xCC);
	for (auto at : a_calls) std::ranges::copy(kCallIsChild, code.begin() + at);
	return code;
}

static void Sites()
{
	auto one = Code(0x80, { 0x32 });
	CHECK(FindIsChildCall(one, 0x32).status == SiteStatus::kExpected);
	auto moved = FindIsChildCall(one, 0x30);
	CHECK(moved.status == SiteStatus::kRelocated && moved.offset == 0x32);

	auto two = Code(0x100, { 0x20, 0x87 });
	auto exact = FindIsChildCall(two, 0x87);
	CHECK(exact.status == SiteStatus::kExpected && exact.offset == 0x87 && exact.candidates.size() == 2);
	CHECK(FindIsChildCall(two, 0x50).status == SiteStatus::kAmbiguous);
	CHECK(!FindIsChildCall(two, 0x50).Usable());

	CHECK(FindIsChildCall(Code(0x80, {}), 0x32).status == SiteStatus::kNotFound);
	CHECK(FindIsChildCall(Code(0x80, {}), 0x7FFF).status == SiteStatus::kNotFound);
	CHECK(FindIsChildCall(Code(0x40, { 0x3A }), 0).offset == 0x3A);
	CHECK(FindIsChildCall({}, 0).status == SiteStatus::kNotFound);

	// Already patched by someone else: call [rax+830h]
	auto patched = one;
	patched[0x34] = 0x30; patched[0x35] = 0x08;
	CHECK(!FindIsChildCall(patched, 0x32).Usable());

	// REX.B makes it call [r8+2F0h]
	auto rex = one;
	rex[0x31] = 0x41;
	CHECK(FindIsChildCall(rex, 0x10).status == SiteStatus::kNotFound);
}

static void Functions()
{
	std::vector<std::uint8_t> image(0x3000, 0);
	Put<std::uint16_t>(image, 0, 0x5A4D);
	Put<std::uint32_t>(image, 0x3C, 0x80);
	Put<std::uint32_t>(image, 0x80, 0x4550);
	const std::size_t opt = 0x98;
	Put<std::uint16_t>(image, opt, 0x20B);
	Put<std::uint32_t>(image, opt + 0x6C, 16);
	Put<std::uint32_t>(image, opt + 0x70 + 24, 0x2000);
	Put<std::uint32_t>(image, opt + 0x74 + 24, 4 * 12);
	auto entry = [&](int i, std::uint32_t b, std::uint32_t e, std::uint32_t u) {
		Put(image, 0x2000 + i * 12, b); Put(image, 0x2004 + i * 12, e); Put(image, 0x2008 + i * 12, u);
	};
	entry(0, 0x1000, 0x1040, 0x2800);
	entry(1, 0x1040, 0x1200, 0x2820);  // chained to entry 0, with an odd unwind code count
	entry(2, 0x1200, 0x1300, 0x2800);  // adjacent but separate
	entry(3, 0x1400, 0x1500, 0x2800);
	image[0x2800] = 0x01;
	image[0x2820] = 0x01 | (4 << 3);
	image[0x2822] = 3;
	Put<std::uint32_t>(image, 0x2824 + 8, 0x1000);
	Put<std::uint32_t>(image, 0x2824 + 12, 0x1040);
	Put<std::uint32_t>(image, 0x2824 + 16, 0x2800);

	auto table = GetFunctionTable(image.data());
	CHECK(table && table->count == 4);
	CHECK(GetFunctionSize(image.data(), *table, 0x1000) == 0x200u);
	CHECK(GetFunctionSize(image.data(), *table, 0x1200) == 0x100u);
	CHECK(GetFunctionSize(image.data(), *table, 0x1400) == 0x100u);
	CHECK(!GetFunctionSize(image.data(), *table, 0x1010));
	CHECK(!GetFunctionSize(image.data(), *table, 0x1600));
	image[0] = 0;
	CHECK(!GetFunctionTable(image.data()));
}

static void VTables()
{
	std::vector<std::uint8_t> image(0x1000, 0);
	const auto base = reinterpret_cast<std::uint64_t>(image.data());
	auto       readable = [&](std::uint64_t r, std::size_t n) { return r + n <= image.size(); };
	Put<std::uint64_t>(image, 0x100, base + 0x200);
	Put<std::uint32_t>(image, 0x200, 1);
	Put<std::uint32_t>(image, 0x204, 0xA0);
	Put<std::uint32_t>(image, 0x20C, 0x300);
	Put<std::uint32_t>(image, 0x214, 0x200);
	std::memcpy(image.data() + 0x310, ".?AVCharacter@@", 16);
	auto info = DescribeVTable(image.data(), image.data() + 0x108, readable);
	CHECK(info && info->subobjectOffset == 0xA0 && info->typeName == ".?AVCharacter@@");
	Put<std::uint32_t>(image, 0x214, 0x204);
	CHECK(!DescribeVTable(image.data(), image.data() + 0x108, readable));
	Put<std::uint64_t>(image, 0x100, base + 0x100000);
	CHECK(!DescribeVTable(image.data(), image.data() + 0x108, readable));
	Put<std::uint64_t>(image, 0x100, 0);
	CHECK(!DescribeVTable(image.data(), image.data() + 0x108, readable));
}

static void Config(const char* a_shipped)
{
	std::istringstream text("\xEF\xBB\xBF[General]\r\nbEnabled = 0 ; off\r\nBENABLED=true\n[X]\nbad = maybe\n0x12~My Mod - A.esp\n");
	Ini ini;
	ini.Load(text);
	CHECK(ini.GetBool("general", "benabled", false));
	CHECK(ini.GetBool("X", "bad", true));
	CHECK(ini.Section("x").size() == 2);
	auto spec = ParseFormSpec(ini.Section("X")[1].key);
	CHECK(spec && spec->localID == 0x12 && spec->plugin == "My Mod - A.esp");
	CHECK(!ParseFormSpec("0x~a.esp") && !ParseFormSpec("12zz~a.esp") && !ParseFormSpec("12~") && !ParseFormSpec("12"));

	std::ifstream file(a_shipped);
	CHECK(file.good());
	Ini shipped;
	shipped.Load(file);
	auto guards = shipped.Section("QuestGuards");
	CHECK(guards.size() == 4);
	for (auto& g : guards) CHECK(ParseFormSpec(g.key) && !g.value.empty());
	CHECK(shipped.Section("Exclusions").empty() && shipped.Section("AliasGuards").empty());
	CHECK(shipped.GetBool("General", "bEnabled", false) && !shipped.GetBool("Diagnostics", "bDryRun", true));
}

int main(int argc, char** argv)
{
	Sites();
	Functions();
	VTables();
	Config(argc > 1 ? argv[1] : "dist/SKSE/Plugins/MortalByNature.ini");
	std::printf(failures ? "%d check(s) failed\n" : "all checks passed\n", failures);
	return failures != 0;
}
