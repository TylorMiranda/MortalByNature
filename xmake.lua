-- Mortal by Nature: one DLL for Skyrim SE, AE and VR through Address Library.

set_config("skyrim_se", true)
set_config("skyrim_ae", true)
set_config("skyrim_vr", true)

includes("lib/commonlibsse-ng")

set_project("MortalByNature")
set_version("0.1.0")
set_license("GPL-3.0")
set_languages("c++23")
set_warnings("allextra")

add_rules("mode.debug", "mode.releasedbg")
add_rules("plugin.vsxmake.autoupdate")

target("MortalByNature")
    add_rules("commonlibsse-ng.plugin", {
        name = "MortalByNature",
        author = "Thorium AI",
        description = "Separates mortality from age classification for child NPCs."
    })

    add_files("src/**.cpp")
    add_headerfiles("src/**.h")
    add_includedirs("src")
    set_pcxxheader("src/pch.h")
