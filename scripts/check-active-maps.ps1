[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$GameDirectory,
    [string]$Checker = "$PSScriptRoot/../build/Release/sampe-img-check.exe"
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $GameDirectory).Path
$paths = [Collections.Generic.List[string]]::new()
$skipped = 0
foreach ($line in [IO.File]::ReadAllLines((Join-Path $root 'data/gta.dat'))) {
    $record = ($line -split '#',2)[0].Trim()
    if ($record -notmatch '^(IDE|IPL)\s+(.+)$') { continue }
    $kind = $Matches[1]
    $relative = $Matches[2].Replace('/','\')
    if ($relative -notmatch '^data\\maps\\') { continue }
    if ($relative -match '[:*?"<>|]' -or $relative.Split('\') -contains '..' -or
        [IO.Path]::GetExtension($relative) -ne ".$kind") { throw 'Invalid map path' }
    $path = [IO.Path]::GetFullPath((Join-Path $root $relative))
    $base = (Join-Path $root 'data/maps') + '\'
    if (!$path.StartsWith($base,[StringComparison]::OrdinalIgnoreCase)) { throw 'Map outside data/maps' }
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing active map $relative" }
    $section = if ($kind -eq 'IDE') { '^(objs|anim|tobj)$' } else { '^inst$' }
    $supported = $false
    $reader = [IO.File]::OpenText($path)
    try {
        while ($null -ne ($row = $reader.ReadLine())) {
            if (($row -split '#',2)[0].Trim() -cmatch $section) { $supported = $true; break }
        }
    } finally { $reader.Dispose() }
    if ($supported) { $paths.Add($path) } else { $skipped++ }
}
if (!$paths.Count) { throw 'No supported active text maps' }
"Checking $($paths.Count) active maps. Skipped $skipped without supported sections."
& $Checker @paths
if ($LASTEXITCODE) { throw 'Map validation failed' }
