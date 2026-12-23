#pragma once

#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// The Windows headers define ERROR as a macro, which breaks REX::ERROR.
#ifdef ERROR
#	undef ERROR
#endif

using namespace std::literals;
