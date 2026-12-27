[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)] [string] $Launcher,
    [Parameter(Mandatory = $true)] [string] $GameDirectory,
    [Parameter(Mandatory = $true)] [string] $ServerLog,
    [Parameter(Mandatory = $true)] [string] $Nickname,
    [ValidateRange(1, 65535)] [int] $Port = 17777
)

# Keep this compatible with Windows PowerShell 2.0 in a clean Windows 7 guest.
Set-StrictMode -Version 2
$ErrorActionPreference = 'Stop'
$os = [Environment]::OSVersion
if ($os.Version.Major -ne 6 -or $os.Version.Minor -ne 1 -or $os.Version.Build -ne 7601 -or
    $env:PROCESSOR_ARCHITECTURE -ne 'x86' -or $env:PROCESSOR_ARCHITEW6432) {
    throw 'This test requires Windows 7 SP1 running in a native x86 OS.'
}
if ($Nickname -notmatch '\A\S{1,24}\z') {
    throw 'Use a dedicated test nickname of 1 to 24 non-space characters.'
}

$launcherFile = Get-Item -LiteralPath $Launcher
$game = Get-Item -LiteralPath $GameDirectory
if ($launcherFile -isnot [IO.FileInfo] -or $game -isnot [IO.DirectoryInfo]) {
    throw 'Specify an Enhanced launcher executable and an existing GTA folder.'
}

function Read-ServerLog {
    $file = Get-Item -LiteralPath $ServerLog
    if ($file -isnot [IO.FileInfo] -or $file.Length -gt 4MB) {
        throw 'Use a fresh log from the dedicated open.mp test server.'
    }
    return [IO.File]::ReadAllText($file.FullName)
}

function Get-TestGame {
    Get-Process -Name gta_sa -ErrorAction SilentlyContinue | Where-Object {
        $_.Path -eq (Join-Path $game.FullName 'gta_sa.exe')
    }
}

if (Get-Process -Name gta_sa,samp -ErrorAction SilentlyContinue) {
    throw 'Close existing GTA and SA-MP processes before the test.'
}
$joinPattern = '\[join\]\s+' + [regex]::Escape($Nickname) +
    ' has joined the server \([0-9]+:127\.0\.0\.1\)'
$previousJoins = [regex]::Matches((Read-ServerLog), $joinPattern).Count

$ui = Start-Process -FilePath $launcherFile.FullName -PassThru
try {
    for ($attempt = 0; $attempt -lt 24; $attempt++) {
        $ui.Refresh()
        if ($ui.HasExited -or $ui.MainWindowHandle -ne [IntPtr]::Zero) {
            break
        }
        Start-Sleep -Milliseconds 250
    }
    if ($ui.HasExited -or $ui.MainWindowHandle -eq [IntPtr]::Zero) {
        throw 'The Enhanced launcher window did not appear.'
    }
} finally {
    if (-not $ui.HasExited) {
        [void]$ui.CloseMainWindow()
        if (-not $ui.WaitForExit(5000)) {
            $ui.Kill()
            $ui.WaitForExit()
        }
    }
}
Write-Output 'PASS Launcher window on Windows 7 SP1 x86'

$arguments = '--connect-local "' + $game.FullName + '" ' + $Port
$client = Start-Process -FilePath $launcherFile.FullName -ArgumentList $arguments -PassThru
try {
    if (-not $client.WaitForExit(10000) -or $client.ExitCode -ne 0) {
        throw 'Enhanced failed to start the original SA-MP launcher for the loopback connection.'
    }
    for ($attempt = 0; $attempt -lt 120; $attempt++) {
        $joined = [regex]::Matches((Read-ServerLog), $joinPattern).Count -gt $previousJoins
        if ($joined -and (Get-TestGame)) {
            Write-Output "PASS $Nickname joined the loopback server on port $Port"
            return
        }
        Start-Sleep -Milliseconds 500
    }
    throw 'The server log did not record a new loopback join from the test player.'
} finally {
    if (-not $client.HasExited) {
        $client.Kill()
        $client.WaitForExit()
    }
    foreach ($process in @(Get-TestGame)) {
        if (-not $process.HasExited) {
            [void]$process.CloseMainWindow()
        }
    }
}
