[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release', 'RelWithDebInfo')]
    [string] $Configuration = 'Debug',
    [string] $VisualStudioPath,
    [ValidatePattern('^(?:\d+\.\d+\.\d+\.\d+)?$')]
    [string] $WindowsSdkVersion = '10.0.19041.0',
    [switch] $Test
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

if (-not $VisualStudioPath) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) {
        throw 'Visual Studio Installer was not found. Specify -VisualStudioPath for an existing VS 2022 installation.'
    }
    $VisualStudioPath = & $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
}
if (-not $VisualStudioPath) {
    throw 'Visual Studio 2022 with the MSVC x86 tools is required.'
}
$vcvars = Join-Path $VisualStudioPath 'VC/Auxiliary/Build/vcvarsall.bat'
if (-not (Test-Path -LiteralPath $vcvars)) {
    throw "Cannot find vcvarsall.bat at $vcvars"
}
Get-Command cmake, ninja, ctest -ErrorAction Stop | Out-Null

$temp = Join-Path $root 'build/temp'
New-Item -ItemType Directory -Force -Path $temp | Out-Null
$savedTemp = $env:TEMP
$savedTmp = $env:TMP
$savedVcvars = $env:SAMPE_VCVARS
$env:TEMP = $temp
$env:TMP = $temp
$env:SAMPE_VCVARS = $vcvars
$buildDir = "build/$Configuration"
$command = 'call "%SAMPE_VCVARS%" x86' + " $WindowsSdkVersion -vcvars_ver=14.44" +
    " && cmake -S . -B $buildDir -G Ninja -DCMAKE_BUILD_TYPE=$Configuration" +
    " && cmake --build $buildDir"
if ($Test) {
    $command += " && ctest --test-dir $buildDir --output-on-failure"
}
Push-Location -LiteralPath $root
try {
    & $env:ComSpec /d /c $command
    if ($LASTEXITCODE -ne 0) {
        throw "Native x86 build or test failed with exit code $LASTEXITCODE."
    }
} finally {
    Pop-Location
    $env:TEMP = $savedTemp
    $env:TMP = $savedTmp
    $env:SAMPE_VCVARS = $savedVcvars
}
