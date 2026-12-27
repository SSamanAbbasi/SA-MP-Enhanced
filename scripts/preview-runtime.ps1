[CmdletBinding()]
param(
    [ValidatePattern('^[a-zA-Z0-9][a-zA-Z0-9_-]{0,40}$')][string]$Name = 'runtime-01',
    [Parameter(Mandatory)][ValidateSet('timers','frames','mouse','d3d9')][string[]]$Fixes,
    [switch]$Launch
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$game = Join-Path $root "game-test/$Name/game"
$build = Join-Path $PSScriptRoot '../build/Release'
$previous = $env:SAMPE_LOCAL_PROFILE
try {
    & "$PSScriptRoot/use-local-profile.ps1"
    & "$build/engine_tests.exe" --inspect $game
    if ($LASTEXITCODE) { throw 'Private game profile or call layout mismatch' }
    $loader = (Get-FileHash -LiteralPath "$game/dinput8.dll").Hash
    if ($loader -ine '7212baab459e5bd9b648f03afa11d29869a71d8a1578e679f7479ca0bcbd83fa') {
        throw 'Loader mismatch'
    }
    $plugin = (Get-FileHash -LiteralPath "$game/scripts/sampe-runtime.asi").Hash
    if ($plugin -ne (Get-FileHash -LiteralPath "$build/sampe-runtime.asi").Hash) {
        throw 'Stage a fresh copy matching the Release build'
    }
    $flags = ($Fixes | ForEach-Object { $_.ToLowerInvariant() } | Sort-Object -Unique) -join ','
    if (!$Launch) {
        "Preflight passed for $flags. No game launched."
        return
    }
    # The optional preview is an interactive single-player run only.
    $start = [Diagnostics.ProcessStartInfo]::new((Join-Path $game 'gta_sa.exe'))
    $start.UseShellExecute = $false
    $start.WorkingDirectory = $game
    $start.EnvironmentVariables['SAMPE_LOCAL_PROFILE'] = $env:SAMPE_LOCAL_PROFILE
    $start.EnvironmentVariables['SAMPE_ENGINE_FIXES'] = $flags
    $start.EnvironmentVariables['SAMPE_WINDOW_FIXES'] = if ($Fixes -contains 'mouse') { 'capture' } else { '' }
    $process = [Diagnostics.Process]::Start($start)
    $process.Dispose()
} finally {
    $env:SAMPE_LOCAL_PROFILE = $previous
}
