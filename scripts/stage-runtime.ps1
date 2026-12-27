[CmdletBinding()]
param([ValidatePattern('^[a-zA-Z0-9][a-zA-Z0-9_-]{0,40}$')][string]$Name = 'runtime-01')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$source = Join-Path $root 'game-test/phase-03/game'
$dest = Join-Path $root "game-test/$Name/game"
$build = Join-Path $PSScriptRoot '../build/Release'
$loader = Join-Path $root 'tools/ual-10.1.4-x86/dinput8.dll'
$plugin = Join-Path $build 'sampe-runtime.asi'
if (Test-Path -LiteralPath $dest) { throw 'Destination already exists. Choose a new private test name.' }
# SHA-256 of the public v10.1.4 Win32 loader. Never add game hashes here.
if ((Get-FileHash -LiteralPath $loader).Hash -ine '7212baab459e5bd9b648f03afa11d29869a71d8a1578e679f7479ca0bcbd83fa') {
    throw 'Unexpected Ultimate ASI Loader build'
}
foreach ($file in $loader,$plugin) {
    $pe = & "$PSScriptRoot/audit-pe.ps1" -Path $file -RequireX86
    if (!$pe.IsDll -or $pe.IsManaged) { throw 'Expected a native x86 module' }
}
$previous = $env:SAMPE_LOCAL_PROFILE
try {
    & "$PSScriptRoot/use-local-profile.ps1"
    & "$build/engine_tests.exe" --inspect $source
    if ($LASTEXITCODE) { throw 'Source profile or engine layout mismatch' }
    $items = @(Get-ChildItem -LiteralPath $source -Force -Recurse)
    foreach ($item in $items) {
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Unexpected link in test source' }
        if ($item.Extension -ieq '.asi' -or $item.Name -in 'dinput8.dll','global.ini','plugins','scripts','update') {
            throw 'Test source already contains loader files or extensions'
        }
    }
    New-Item -ItemType Directory -Path $dest | Out-Null
    foreach ($item in $items) {
        if ($item.PSIsContainer) { continue }
        $target = Join-Path $dest $item.FullName.Substring($source.Length + 1)
        [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)) | Out-Null
        [IO.File]::Copy($item.FullName, $target, $false)
    }
    & "$build/engine_tests.exe" --inspect $dest
    if ($LASTEXITCODE) { throw 'Copy did not match private profile or expected engine layout' }
    [IO.Directory]::CreateDirectory("$dest/scripts") | Out-Null
    [IO.File]::Copy($plugin, "$dest/scripts/sampe-runtime.asi", $false)
    [IO.File]::Copy("$PSScriptRoot/../docs/RUNTIME_NOTICES.md", "$dest/RUNTIME_NOTICES.md", $false)
    @('[GlobalSets]','LoadFromScriptsOnly=1','DontLoadFromDllMain=1') |
        Set-Content -LiteralPath "$dest/global.ini" -Encoding ascii
    [IO.File]::Copy($loader, "$dest/dinput8.dll", $false)
    foreach ($pair in @(@($loader,"$dest/dinput8.dll"), @($plugin,"$dest/scripts/sampe-runtime.asi"))) {
        if ((Get-FileHash -LiteralPath $pair[0]).Hash -ne (Get-FileHash -LiteralPath $pair[1]).Hash) {
            throw 'Staged runtime integrity check failed'
        }
    }
    "Private test copy ready at $dest. No game launched or registry settings changed."
} finally {
    $env:SAMPE_LOCAL_PROFILE = $previous
}
