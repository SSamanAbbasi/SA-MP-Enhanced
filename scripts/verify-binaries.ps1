[CmdletBinding(DefaultParameterSetName = 'Observed')]
param(
    [Parameter(ParameterSetName = 'Observed')]
    [string]$ObservedManifest = (Join-Path $PSScriptRoot '../../binaries-private/observed-installation.json'),
    [Parameter(Mandatory, ParameterSetName = 'Approved')]
    [string]$ApprovedManifest,
    [string]$GameDirectory = (Join-Path $PSScriptRoot '../../GTA.San.Andreas')
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Get-RegularBinary {
    param([string]$Root, [string]$RelativePath)
    if ([string]::IsNullOrWhiteSpace($RelativePath) -or [IO.Path]::IsPathRooted($RelativePath)) {
        throw "Expected a relative binary path: $RelativePath"
    }

    $item = $null
    $path = $Root
    foreach ($segment in $RelativePath -split '[/\\]') {
        if ([string]::IsNullOrWhiteSpace($segment) -or $segment -in '.', '..' -or
            $segment.IndexOfAny([IO.Path]::GetInvalidFileNameChars()) -ge 0 -or
            $segment.EndsWith('.') -or $segment.EndsWith(' ')) {
            throw "Invalid manifest path: $RelativePath"
        }
        $path = Join-Path $path $segment
        $item = Get-Item -LiteralPath $path -Force
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw "Reparse points are excluded from verification: $RelativePath"
        }
    }
    if ($item -isnot [IO.FileInfo]) {
        throw "Expected a regular binary: $RelativePath"
    }
    $item
}

$game = Get-Item -LiteralPath $GameDirectory -Force
if ($game -isnot [IO.DirectoryInfo] -or ($game.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw "Expected a regular game directory: $GameDirectory"
}

$approved = $PSCmdlet.ParameterSetName -eq 'Approved'
$manifestPath = if ($approved) { $ApprovedManifest } else { $ObservedManifest }
$kind = if ($approved) { 'ApprovedOriginalBinaryFingerprints' } else { 'ObservedInstallationBaseline' }
$manifest = Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
if ($manifest.Schema -ne 1 -or $manifest.Kind -cne $kind) {
    throw "Invalid manifest schema. Expected schema 1 of kind $kind."
}

$versions = @{
    'gta_sa.exe' = 'GTA SA 1.0 US'
    'samp.exe' = 'SA-MP 0.3.7-R5-1'
    'samp.dll' = 'SA-MP 0.3.7-R5-1'
}

if (@($manifest.Binaries).Count -eq 0) {
    throw 'The manifest contains no binary entries.'
}
$seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$results = @(
    foreach ($entry in $manifest.Binaries) {
        if ($entry.Sha256 -notmatch '\A[0-9a-fA-F]{64}\z') {
            throw "Invalid SHA-256 for $($entry.RelativePath)."
        }
        $file = Get-RegularBinary -Root $game.FullName -RelativePath $entry.RelativePath
        if (-not $seen.Add($file.FullName)) {
            throw "Duplicate manifest entry: $($entry.RelativePath)"
        }

        if ($approved -and (-not $versions.ContainsKey($entry.RelativePath) -or
            $entry.Version -cne $versions[$entry.RelativePath] -or
            [string]::IsNullOrWhiteSpace($entry.Evidence))) {
            throw "Approved entries require the expected version and trusted evidence: $($entry.RelativePath)"
        }
        if ((Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash -ine $entry.Sha256) {
            throw "SHA-256 mismatch: $($entry.RelativePath)"
        }
        if ($approved) {
            $pe = & (Join-Path $PSScriptRoot 'audit-pe.ps1') -Path $file.FullName -RequireX86
            if ($pe.IsDll -ne ($file.Extension -ieq '.dll')) {
                throw "Unexpected PE binary type: $($entry.RelativePath)"
            }
            if ($entry.RelativePath -ieq 'gta_sa.exe' -and '.HOODLUM' -in $pe.Sections) {
                throw 'Modified GTA executable is ineligible for stock GTA SA 1.0 US verification.'
            }
        }
        [pscustomobject]@{
            RelativePath = $entry.RelativePath
            Status = if ($approved) { 'MatchesApprovedFingerprint' } else { 'MatchesObservedBaseline' }
        }
    }
)

if ($approved) {
    foreach ($required in $versions.Keys) {
        if (-not $seen.Contains((Join-Path $game.FullName $required))) {
            throw "Approved manifest is missing $required."
        }
    }
}
$results
