set_xmakever("3.0.0")

-- CommonLibSF next to this repository, under either name
includes(os.isdir(path.join(os.scriptdir(), "../../commonlibsf")) and "../../commonlibsf" or "../../CommonLibSF-libxse")

set_project("TerminalBgBridge")
set_version("0.1.0")
set_license("GPL-3.0-or-later")
set_arch("x64")
set_languages("c++23")
set_warnings("allextra")
set_encodings("utf-8")

add_rules("mode.debug", "mode.releasedbg")

target("TerminalBgBridge", function()
    add_rules("commonlibsf.plugin", {
        name = "Terminal Background Bridge",
        author = "LX6R",
        description = "SFSE companion for the Terminal Redesign: terminal look for the vanilla menus, with the live world behind them",
        options = {
            address_library = true,
            layout_dependent = true
        }
    })

    add_files("src/**.cpp")
    add_headerfiles("src/**.h")
    add_includedirs("src")
    set_pcxxheader("src/pch.h")
    add_syslinks("user32", "psapi")
end)
