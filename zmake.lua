solution("zionjs", function()
    configurations { "dll-release", "dll-debug" }
    platforms { "x64" }
    removeplatforms {"x32"}
    removeconfigurations {"lib-debug", "lib-release"}

    local function windows(kind, folder, output)
        category(kind)
        runtime("Static")
        directory("build")
        sourcedirs {folder}
        targetdir("bin")
        symbolspath("build/%{cfg.buildcfg}/%{prj.name}.pdb")
        targetname(output)
        targetsuffix("")
        filter "configurations:dll-debug"
            targetsuffix("-d")
        filter {}
        includedirs {"include", "include/luajit"}
        libdirs {"lib"}
        defines {"LUA_BUILD_AS_DLL"}
        defines {"_CRT_SECURE_NO_WARNINGS", "NOMINMAX", "UNICODE", "_UNICODE"}
        buildoptions {"/utf-8"}
    end

    project("zionjs", function()
        windows("SharedLib", "src", "zionjs")
        cppdialect("C++17")
        files {"include/zionjs.h", "3rdparty/wke.h", "3rdparty/pugixml/pugixml.cpp"}
        includedirs {"3rdparty","3rdparty/pugixml"}
        defines {"PUGIXML_WCHAR_MODE"}
        links {"lua51","Ole32","User32","Gdi32","Advapi32"}
        implibdir("lib")
        postbuildcmds {} -- already emitted directly to bin
    end)
    project("demo", function()
        windows("WindowedApp", "examples", "demo")
        filter "system:windows"
            entrypoint "wWinMainCRTStartup"
        filter {}
        links {"zionjs","lua51","Shell32","User32"}
    end)
end)
