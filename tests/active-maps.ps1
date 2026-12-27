param([Parameter(Mandatory)][string]$Checker)
$ErrorActionPreference = 'Stop'
$root = Join-Path (Split-Path -Parent (Resolve-Path -LiteralPath $Checker).Path) ("maps-آزمایش " + [guid]::NewGuid())
$maps = Join-Path $root 'data/maps'
$manifest = Join-Path $root 'data/gta.dat'
$script = "$PSScriptRoot/../scripts/check-active-maps.ps1"

function Assert-MapScan([string[]]$Lines, [string]$Expected, [bool]$ShouldFail) {
    Set-Content -LiteralPath $manifest -Value $Lines -Encoding ascii
    $script:scanError = $null
    $report = & {
        try { & $script -GameDirectory $root -Checker $Checker }
        catch { $script:scanError = $_.Exception.Message; $script:scanError }
    } 2>&1 | Out-String
    $failed = $null -ne $script:scanError
    if ($failed -ne $ShouldFail -or $report -notmatch $Expected) {
        throw "Unexpected map scan result for $Lines. $report"
    }
}

[IO.Directory]::CreateDirectory($maps) | Out-Null
try {
    foreach ($file in 'a.ide','b.ide') {
        Set-Content -LiteralPath "$maps/$file" -Encoding ascii -Value @('objs','42,object,tex,100,0','end')
    }
    Set-Content -LiteralPath "$maps/c.ipl" -Encoding ascii -Value @('occl','end')
    Assert-MapScan @('IDE data/maps/a.ide','# IDE data/maps/b.ide','IPL data/maps/c.ipl') 'Skipped 1' $false
    Assert-MapScan @('IDE data/maps/b.ide','IDE data/maps/a.ide') 'a\.ide line 2: Duplicate model 42 first defined in .*b\.ide line 2' $true
    Assert-MapScan @('IDE data/maps/missing.ide') 'Missing active map' $true
    Assert-MapScan @('IDE data/maps/../other.ide') 'Invalid map path' $true
    exit 0
} finally {
    foreach ($file in 'a.ide','b.ide','c.ipl') { [IO.File]::Delete("$maps/$file") }
    [IO.File]::Delete($manifest)
    [IO.Directory]::Delete($maps)
    [IO.Directory]::Delete("$root/data")
    [IO.Directory]::Delete($root)
}
