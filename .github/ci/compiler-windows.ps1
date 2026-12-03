param([version]$Version, [ValidateSet("floor", "current")][string]$Profile)

$ErrorActionPreference = "Stop"

if ($Version -eq "19.27") {
    $installer = Join-Path $env:RUNNER_TEMP "vs2019_buildtools.exe"
    Invoke-WebRequest "https://aka.ms/vs/16/release/vs_buildtools.exe" -OutFile $installer
    $signature = Get-AuthenticodeSignature $installer
    if ($signature.Status -ne "Valid" -or $signature.SignerCertificate.Subject -notlike "*O=Microsoft Corporation,*") {
        throw "Invalid Microsoft Build Tools installer signature"
    }

    $installation = Join-Path $env:RUNNER_TEMP "vs2019"
    $options = @("--quiet", "--wait", "--norestart", "--nocache", "--installPath", "`"$installation`"",
                 "--add", "Microsoft.VisualStudio.Workload.VCTools",
                 "--add", "Microsoft.VisualStudio.Component.VC.14.27.x86.x64",
                 "--add", "Microsoft.VisualStudio.Component.Windows10SDK.19041")
    $process = Start-Process -Wait -PassThru $installer -ArgumentList $options
    if ($process.ExitCode -notin @(0, 3010)) { throw "VS 2019 installer returned $($process.ExitCode)" }
    $activation = Join-Path $installation "Common7\Tools\VsDevCmd.bat"
    $toolset = "-arch=x64 -host_arch=x64 -vcvars_ver=14.27 -winsdk=10.0.19041.0"
} else {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $instance = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json -utf8 | Out-String | ConvertFrom-Json
    $installation = $instance.installationPath
    if (-not $installation) { throw "Cannot locate the installed MSVC tools" }
    $expected = (Get-Content -Raw (Join-Path $PSScriptRoot "compiler-visual-studio-version.txt")).Trim()
    if ($instance.catalog.productDisplayVersion -ne $expected) {
        throw "Expected Visual Studio $expected, found $($instance.catalog.productDisplayVersion) in $installation"
    }
    Write-Host "Visual Studio $expected in $installation"
    $activation = Join-Path $installation "VC\Auxiliary\Build\vcvarsall.bat"
    $toolset = "x64"
}

if (-not (Test-Path -LiteralPath $activation -PathType Leaf)) { throw "Missing MSVC environment script: $activation" }
Write-Host "Activating $activation $toolset"
$start = [System.Diagnostics.ProcessStartInfo]::new($env:ComSpec)
$start.UseShellExecute = $false
$start.Environment["CCMATH_VS_ENV"] = $activation
$start.Environment["CCMATH_COMPILER_CHECK"] = Join-Path $PSScriptRoot "compiler-check.py"
$options = if ($Profile -eq "current") { "--run-consumer" } else { "" }
$start.Arguments = '/d /v:off /c call "%CCMATH_VS_ENV%" {0} && (set WindowsSDKVersion) && where.exe cl.exe && python "%CCMATH_COMPILER_CHECK%" msvc {1} cl {2}' -f
    $toolset, $Version, $options

$process = [System.Diagnostics.Process]::Start($start)
$process.WaitForExit()
exit $process.ExitCode
