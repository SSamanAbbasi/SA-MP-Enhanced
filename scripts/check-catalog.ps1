$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$raw = Get-Content -Raw -Encoding UTF8 "$root/patches/catalog.json"
if ($raw -match '(?i)[a-f0-9]{64}') { throw 'Private hash in public catalog' }
$entries = $raw | ConvertFrom-Json
$expected = foreach ($group in 'GTA','GFX','TIM','R5','GUI','NET','MEM','AST','MAP','MOD','WIN') {
    foreach ($number in 1..20) { '{0}-{1:000}' -f $group,$number }
}
if (Compare-Object $expected $entries.id) { throw 'Missing, duplicate or unknown patch ID' }
foreach ($row in $entries) {
    foreach ($key in 'id','component','title','problem','status','priority','evidence','affectedFingerprints',
        'rootCause','implementation','references','licensing','dependencies','conflicts','risk',
        'defaultEnabled','tests','benchmark','compatibility','recovery') {
        if ($key -notin $row.PSObject.Properties.Name) { throw "$($row.id) lacks $key" }
    }
    if ($row.status -cnotin 'NOT INVESTIGATED','UNDER INVESTIGATION','CONFIRMED DEFECT','NOT REPRODUCIBLE',
        'ALREADY FIXED UPSTREAM','IMPLEMENTED','TESTING','VERIFIED','VERIFIED WITH LIMITATIONS','BLOCKED',
        'REJECTED','NOT APPLICABLE') { throw "Invalid status for $($row.id)" }
    if ($row.defaultEnabled -or $row.status -in 'IMPLEMENTED','TESTING','VERIFIED','VERIFIED WITH LIMITATIONS') {
        if (!$row.evidence -or !$row.implementation -or !$row.tests.Count -or !$row.references.Count) {
            throw "Missing evidence for $($row.id)"
        }
        foreach ($test in $row.tests) {
            if ($test -eq 'active-maps.ps1' -and (Test-Path "$root/tests/$test") -and
                (Select-String -Path "$root/.github/workflows/native-x86.yml" -SimpleMatch "tests/$test" -Quiet)) {
                continue
            }
            if (!(Select-String -Path "$root/CMakeLists.txt" -SimpleMatch "NAME $test COMMAND" -Quiet)) {
                throw "Missing CTest registration for $test"
            }
        }
    }
}
"Checked $($entries.Count) catalog entries"
