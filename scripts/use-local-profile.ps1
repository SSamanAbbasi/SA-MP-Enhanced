[CmdletBinding()]
param([string]$PrivateDirectory = "$PSScriptRoot/../../binaries-private")
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $PrivateDirectory).Path
$game = Get-Content -Raw -LiteralPath "$root/observed-installation.json" | ConvertFrom-Json
$client = Get-Content -Raw -LiteralPath "$root/r5-1-candidate/archive-evidence.json" | ConvertFrom-Json
if ($game.Kind -ne 'ObservedInstallationBaseline' -or $client.Kind -ne 'ArchivedR51Candidate') {
    throw 'Unexpected evidence type'
}
$lines = foreach ($name in 'gta_sa.exe','samp.dll','samp.exe') {
    $source = if ($name -eq 'gta_sa.exe') { $game } else { $client }
    $files = @($source.Binaries | Where-Object RelativePath -eq $name)
    if ($files.Count -ne 1 -or $files[0].Sha256 -notmatch '^[a-f0-9]{64}$' -or
        ($name -ne 'gta_sa.exe' -and $files[0].Version -ne 'SA-MP 0.3.7-R5-1')) {
        throw "Invalid evidence for $name"
    }
    $files[0].Sha256.ToLowerInvariant()
}
$path = Join-Path $root 'sampe-local.sha256'
[IO.File]::WriteAllText($path, ($lines -join [char]10) + [char]10, [Text.Encoding]::ASCII)
$env:SAMPE_LOCAL_PROFILE = $path
