[CmdletBinding()]
param(
    [string]$GameDirectory = (Join-Path $PSScriptRoot '../../GTA.San.Andreas'),
    [switch]$RecordBaseline
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$game = Get-Item -LiteralPath $GameDirectory -Force
if ($game -isnot [IO.DirectoryInfo] -or ($game.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw "Expected a regular game directory: $GameDirectory"
}

$pending = [Collections.Generic.Stack[IO.DirectoryInfo]]::new()
$pending.Push($game)
$skipped = [Collections.Generic.List[string]]::new()
$prefixLength = $game.FullName.TrimEnd([char]92).Length + 1
$files = @(
    while ($pending.Count -gt 0) {
        foreach ($item in Get-ChildItem -LiteralPath ($pending.Pop().FullName) -Force) {
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                $skipped.Add($item.FullName.Substring($prefixLength))
            } elseif ($item.PSIsContainer) {
                $pending.Push($item)
            } else {
                $item
            }
        }
    }
)

$binaryNames = 'gta_sa.exe', 'samp.exe', 'samp.dll'
$binaries = @(
    foreach ($item in $files | Where-Object { $_.Extension -in '.dll', '.exe', '.asi' } | Sort-Object FullName) {
        $relative = $item.FullName.Substring($prefixLength)
        $pe = $null
        try {
            $pe = & (Join-Path $PSScriptRoot 'audit-pe.ps1') -Path $item.FullName
        } catch {
            Write-Warning "PE metadata unavailable for $relative. $($_.Exception.Message)"
        }
        $provenance = if ($pe -and $item.Name -ieq 'gta_sa.exe' -and '.HOODLUM' -in $pe.Sections) {
            'ModifiedGtaIneligible'
        } else {
            'ObservedOnly'
        }
        [pscustomobject]@{
            RelativePath = $relative
            Size = $item.Length
            Sha256 = (Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash
            Machine = if ($pe) { $pe.Machine }
            OptionalMagic = if ($pe) { $pe.OptionalMagic }
            Sections = if ($pe) { @($pe.Sections) }
            Provenance = $provenance
        }
    }
)

$report = [pscustomobject]@{
    Schema = 1
    Kind = 'ObservedInstallationBaseline'
    CreatedUtc = [DateTime]::UtcNow.ToString('o')
    GameDirectory = $game.FullName
    FileCount = $files.Count
    TotalBytes = ($files | Measure-Object -Property Length -Sum).Sum
    MissingTopLevelBinaries = @($binaryNames | Where-Object { $_ -notin @($binaries | ForEach-Object RelativePath) })
    Extensions = @($files | Group-Object Extension | Sort-Object Name | Select-Object Name, Count)
    Binaries = $binaries
    SkippedReparsePoints = @($skipped.ToArray())
}

if ($RecordBaseline) {
    $privatePath = Join-Path $PSScriptRoot '../../binaries-private'
    if (-not (Test-Path -LiteralPath $privatePath -PathType Container)) {
        New-Item -ItemType Directory -Path $privatePath | Out-Null
    }
    $private = Get-Item -LiteralPath $privatePath -Force
    if ($private.Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw "Private output must be a regular directory: $privatePath"
    }
    $manifestPath = Join-Path $private.FullName 'observed-installation.json'
    $bytes = [Text.UTF8Encoding]::new($false).GetBytes(($report | ConvertTo-Json -Depth 6))
    $stream = [IO.File]::Open($manifestPath, 'CreateNew', 'Write', 'None')
    try {
        $stream.Write($bytes, 0, $bytes.Length)
    } finally {
        $stream.Dispose()
    }
    Write-Verbose "Recorded observed baseline at $manifestPath"
}

$report
