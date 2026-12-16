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
        files {"src/version.rc","include/zionjs.h", "include/wke.h", "3rdparty/pugixml/pugixml.cpp","3rdparty/cJSON/cJSON.c"}
        includedirs {"src","3rdparty","3rdparty/pugixml","3rdparty/cJSON"}
        defines {"PUGIXML_WCHAR_MODE","CJSON_HIDE_SYMBOLS"}
        links {"lua51","Ole32","User32","Gdi32","Advapi32","Crypt32","Gdiplus"}
        implibdir("lib")
        postbuildcmds {} -- already emitted directly to bin
    end)
    project("tests", function()
        windows("WindowedApp", "tests", "tests")
        filter "system:windows"
            entrypoint "wWinMainCRTStartup"
        filter {}
        links {"zionjs","lua51","wke","Shell32","User32","Comctl32"}
    end)
end)
