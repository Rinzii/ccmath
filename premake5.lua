ccmath = ccmath or {}

local root = _SCRIPT_DIR
local options = {
    {
        name = "ccmath-enable-runtime-simd",
        define = "DISABLE_RUNTIME_SIMD",
        help = "Enable runtime SIMD",
        inverse = true,
    },
    {
        name = "ccmath-enable-runtime-cpu-detection",
        define = "ENABLE_RUNTIME_CPU_DETECTION",
        help = "Detect and cache x86 or ARM64 CPU features at runtime",
    },
    {
        name = "ccmath-disable-runtime-builtin-fma",
        define = "DISABLE_RUNTIME_BUILTIN_FMA",
        help = "Disable native fused multiply-add instructions",
        non_msvc_flag = "-ffp-contract=off",
    },
    {
        name = "ccmath-disable-inline-asm",
        define = "DISABLE_INLINE_ASM",
        help = "Disable inline assembly",
    },
    {
        name = "ccmath-disable-errno",
        define = "DISABLE_ERRNO",
        help = "Disable runtime errno writes",
    },
    {
        name = "ccmath-disable-permissive-errno-constants",
        define = "DISABLE_PERMISSIVE_ERRNO_CONSTANTS",
        help = "Reject errno errors in constant expressions",
    },
    {
        name = "ccmath-disable-fenv",
        define = "DISABLE_FENV",
        help = "Disable host floating-point environment access",
    },
    {
        name = "ccmath-assume-round-nearest-only",
        define = "ASSUME_ROUND_NEAREST_ONLY",
        help = "Assume round-to-nearest at runtime",
    },
    {
        name = "ccmath-freestanding",
        define = "FREESTANDING",
        help = "Use freestanding headers",
    },
    {
        name = "ccmath-disable-reduced-precision-powl",
        define = "DISABLE_REDUCED_PRECISION_POWL",
        help = "Disable the double fallback for powl",
    },
    {
        name = "ccmath-enable-nonstandard-extensions",
        define = "NONSTANDARD_EXTENSIONS",
        help = "Enable nonstandard overloads",
    },
    {
        name = "ccmath-exit-on-rounding-failure",
        define = "EXIT_ON_ROUNDING_FAILURE",
        help = "Exit if the final rounding check is inconclusive",
    },
    {
        name = "ccmath-deterministic",
        define = "DETERMINISTIC",
        help = "Use deterministic math kernels",
        non_msvc_flag = "-ffp-contract=off",
    },
}

for _, option in ipairs(options) do
    newoption {
        trigger = option.name,
        description = option.help,
        allowed = { { "true", "Enable" }, { "false", "Disable" } },
        default = option.inverse and "true" or "false",
    }
end

newoption {
    trigger = "ccmath-simd-prefer",
    description = "x86 target when building without runtime CPU detection",
    allowed = { { "avx2", "AVX2" }, { "sse2", "SSE2" } },
}

function ccmath.include_dirs()
    return { path.join(root, "include") }
end

local function selected(option)
    return _OPTIONS[option.name] == (option.inverse and "false" or "true")
end

function ccmath.defines()
    local defs = { "CCMATH_CONFIGURED" }
    for _, option in ipairs(options) do
        if selected(option) then
            table.insert(defs, "CCM_CONFIG_" .. option.define)
            table.insert(defs, "CCMATH_TARGET_" .. option.define)
        end
    end

    return defs
end

function ccmath.buildoptions()
    local flags = {}
    for _, option in ipairs(options) do
        if option.non_msvc_flag and selected(option) and not string.match(_ACTION or "", "^vs") then
            print("Warning: " .. option.name .. " adds " .. option.non_msvc_flag .. " to targets using CCMath.")
            table.insert(flags, option.non_msvc_flag)
        end
    end

    return flags
end

function ccmath.use()
    includedirs(ccmath.include_dirs())
    defines(ccmath.defines())
    buildoptions(ccmath.buildoptions())

    local preference = _OPTIONS["ccmath-simd-prefer"]
    if _OPTIONS["ccmath-enable-runtime-cpu-detection"] == "true" then
        preference = "sse2"
    end

    if preference and _OPTIONS["ccmath-deterministic"] ~= "true" and _OPTIONS["ccmath-freestanding"] ~= "true" then
        local isa = string.upper(preference)
        filter "architecture:x86 or x86_64"
            defines { "CCMATH_TARGET_" .. isa }
            vectorextensions(isa)

        if preference == "sse2" then
            filter { "architecture:x86_64", "toolset:gcc or clang" }
                buildoptions { "-march=x86-64" }
        end

        filter { "architecture:x86", "toolset:gcc" }
            buildoptions { "-mfpmath=sse" }
        filter {}
    end
end
