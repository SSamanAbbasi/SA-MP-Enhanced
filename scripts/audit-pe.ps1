[CmdletBinding()]
param(
    [Parameter(Mandatory, ValueFromPipeline)]
    [string]$Path,
    [switch]$RequireX86,
    [string]$DumpbinPath
)

begin {
    Set-StrictMode -Version Latest
    $ErrorActionPreference = 'Stop'
}

process {
    $file = Get-Item -LiteralPath $Path -Force
    if ($file -isnot [IO.FileInfo] -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Expected a regular file: $Path"
    }

    $stream = [IO.File]::Open($file.FullName, 'Open', 'Read', 'Read')
    try {
        $reader = [IO.BinaryReader]::new($stream)
        try {
            if ($stream.Length -lt 64 -or $reader.ReadUInt16() -ne 0x5A4D) {
                throw "Invalid DOS header: $Path"
            }
            $stream.Position = 60
            $pe = [long]$reader.ReadUInt32()
            if ($pe -lt 64 -or $pe -gt $stream.Length - 24) {
                throw "Invalid PE header offset: $Path"
            }
            $stream.Position = $pe
            if ($reader.ReadUInt32() -ne 0x00004550) {
                throw "Invalid PE signature: $Path"
            }
            $machine = $reader.ReadUInt16()
            $sectionCount = $reader.ReadUInt16()
            $stream.Position = $pe + 20
            $optionalSize = $reader.ReadUInt16()
            $characteristics = $reader.ReadUInt16()
            $sectionTable = $pe + 24 + $optionalSize
            if ($optionalSize -lt 96 -or $sectionCount -lt 1 -or $sectionCount -gt 96 -or
                $sectionTable + 40 * $sectionCount -gt $stream.Length) {
                throw "Invalid PE optional header or section table: $Path"
            }
            $magic = $reader.ReadUInt16()
            if ($magic -notin 0x010B, 0x020B) {
                throw "Unsupported PE optional header magic: $Path"
            }
            $minimumOptionalSize = if ($magic -eq 0x010B) { 96 } else { 112 }
            if ($optionalSize -lt $minimumOptionalSize) {
                throw "Truncated PE optional header: $Path"
            }
            $stream.Position = $pe + 24 + $minimumOptionalSize - 4
            $directoryCount = $reader.ReadUInt32()
            if ($directoryCount * 8 + $minimumOptionalSize -gt $optionalSize) {
                throw "Truncated PE data directory: $Path"
            }
            $isManaged = $false
            if ($directoryCount -gt 14) {
                $stream.Position = $pe + 24 + $minimumOptionalSize + 14 * 8
                $clrAddress = $reader.ReadUInt32()
                $clrSize = $reader.ReadUInt32()
                $isManaged = $clrAddress -ne 0 -or $clrSize -ne 0
            }
            $stream.Position = $pe + 24 + 48
            $subsystemMajor = $reader.ReadUInt16()
            $subsystemMinor = $reader.ReadUInt16()
            $stream.Position = $pe + 24 + 68
            $subsystem = $reader.ReadUInt16()
            $dllCharacteristics = $reader.ReadUInt16()
            $sections = @(
                for ($index = 0; $index -lt $sectionCount; $index++) {
                    $stream.Position = $sectionTable + 40 * $index
                    [Text.Encoding]::ASCII.GetString($reader.ReadBytes(8)).TrimEnd([char]0)
                }
            )
        } finally {
            $reader.Dispose()
        }
    } finally {
        $stream.Dispose()
    }

    $isX86 = $machine -eq 0x014C -and $magic -eq 0x010B
    if ($RequireX86 -and (-not $isX86 -or $isManaged)) {
        throw "Expected native x86 PE32: $Path"
    }
    $imports = $null
    if ($DumpbinPath) {
        $dumpbin = (Get-Item -LiteralPath $DumpbinPath).FullName
        $start = [Diagnostics.ProcessStartInfo]::new($dumpbin, ('/nologo /imports "{0}"' -f $file.FullName))
        $start.UseShellExecute = $false
        $start.RedirectStandardOutput = $true
        $start.CreateNoWindow = $true
        $tool = [Diagnostics.Process]::Start($start)
        try {
            $imports = $tool.StandardOutput.ReadToEnd()
            $tool.WaitForExit()
            if ($tool.ExitCode -ne 0) {
                throw "dumpbin failed to inspect imports: $Path (exit $($tool.ExitCode))"
            }
        } finally {
            $tool.Dispose()
        }
    }

    [pscustomobject]@{
        File = $file.FullName
        Machine = '0x{0:X4}' -f $machine
        OptionalMagic = '0x{0:X4}' -f $magic
        IsX86Pe32 = $isX86
        IsManaged = $isManaged
        IsDll = ($characteristics -band 0x2000) -ne 0
        Subsystem = $subsystem
        SubsystemVersion = '{0}.{1:D2}' -f $subsystemMajor, $subsystemMinor
        HasDynamicBase = ($dllCharacteristics -band 0x0040) -ne 0
        HasNxCompat = ($dllCharacteristics -band 0x0100) -ne 0
        Sections = $sections
        Imports = $imports
    }
}
