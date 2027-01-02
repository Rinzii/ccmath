include("subprojects/ccmath/premake5.lua")

workspace "ccmath-consumer"
    configurations { "Release" }

project "consumer"
    kind "ConsoleApp"
    architecture(os.hostarch())
    language "C++"
    cppdialect "C++17"
    targetdir "bin"
    files { "main.cpp" }
    ccmath.use()
