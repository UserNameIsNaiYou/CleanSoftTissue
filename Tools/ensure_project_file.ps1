# CleanSoftTissue project file guard.
# UnrealVersionSelector rewrites CleanSoftTissue.uproject as UTF-16 with a machine
# specific engine GUID whenever the project is opened by double click. Both break
# other machines: UnrealBuildTool reads the file as UTF-8 JSON and rejects the byte
# order mark, and a machine GUID only resolves on the machine that wrote it.
#
# This script restores the repository contract before a run or a build:
# UTF-8 without BOM, LF line endings, EngineAssociation CSTEngine58.
# Everything else in the file is preserved.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File Tools\ensure_project_file.ps1
#   powershell -ExecutionPolicy Bypass -File Tools\ensure_project_file.ps1 -CheckOnly
#
# Exit code 0 = file is valid or was repaired, 1 = invalid and not repairable,
# 2 = project file not found.

[CmdletBinding()]
param(
    [switch]$CheckOnly
)

$ErrorActionPreference = 'Stop'

$engineAlias = 'CSTEngine58'

# Repository root holds .git, the UE project lives in Game\.
# The fallbacks keep this script usable before the layout migration, when Tools
# still sits inside Game\CleanSoftTissue.
$repoRoot = $PSScriptRoot
while ($repoRoot -and -not (Test-Path (Join-Path $repoRoot '.git'))) {
    $parent = Split-Path -Parent $repoRoot
    if (-not $parent -or $parent -eq $repoRoot) { $repoRoot = $null; break }
    $repoRoot = $parent
}
if (-not $repoRoot) { $repoRoot = Split-Path -Parent $PSScriptRoot }

$candidates = @(
    (Join-Path $repoRoot 'Game\CleanSoftTissue.uproject'),
    (Join-Path $repoRoot 'Game\CleanSoftTissue\CleanSoftTissue.uproject'),
    (Join-Path $repoRoot 'CleanSoftTissue.uproject')
)
$uprojectPath = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $uprojectPath) {
    Write-Host "[FAIL] Missing CleanSoftTissue.uproject under $repoRoot" -ForegroundColor Red
    exit 2
}

$bytes = [System.IO.File]::ReadAllBytes($uprojectPath)

# Decode with the encoding that matches the byte order mark, if one is present.
$encodingName = 'utf-8'
if ($bytes.Length -ge 2 -and $bytes[0] -eq 0xFF -and $bytes[1] -eq 0xFE) {
    $encodingName = 'utf-16'
    $text = [System.Text.Encoding]::Unicode.GetString($bytes, 2, $bytes.Length - 2)
} elseif ($bytes.Length -ge 2 -and $bytes[0] -eq 0xFE -and $bytes[1] -eq 0xFF) {
    $encodingName = 'utf-16 big endian'
    $text = [System.Text.Encoding]::BigEndianUnicode.GetString($bytes, 2, $bytes.Length - 2)
} elseif ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF) {
    $encodingName = 'utf-8 with BOM'
    $text = [System.Text.Encoding]::UTF8.GetString($bytes, 3, $bytes.Length - 3)
} else {
    $text = [System.Text.Encoding]::UTF8.GetString($bytes)
}

# The repository stores this file with LF line endings, see .gitattributes.
$originalText = $text
$text = $text -replace "`r`n", "`n"

$associationPattern = '"EngineAssociation"\s*:\s*"([^"]*)"'
$associationMatch = [regex]::Match($text, $associationPattern)
if (-not $associationMatch.Success) {
    Write-Host "[FAIL] CleanSoftTissue.uproject has no EngineAssociation field" -ForegroundColor Red
    exit 1
}
$currentAssociation = $associationMatch.Groups[1].Value

$repairs = @()
if ($encodingName -ne 'utf-8') { $repairs += "encoding $encodingName -> utf-8" }
if ($originalText -ne $text) { $repairs += 'line endings CRLF -> LF' }
if ($currentAssociation -ne $engineAlias) {
    $text = $text.Replace($associationMatch.Value, '"EngineAssociation": "' + $engineAlias + '"')
    $repairs += "EngineAssociation $currentAssociation -> $engineAlias"
}

if ($repairs.Count -eq 0) {
    Write-Host "[OK] uproject is UTF-8 without BOM with EngineAssociation $engineAlias" -ForegroundColor Green
    exit 0
}

$summary = $repairs -join ', '
if ($CheckOnly) {
    Write-Host "[FAIL] uproject needs repair: $summary" -ForegroundColor Red
    Write-Host '       Run Tools\ensure_project_file.ps1 to repair it.' -ForegroundColor Red
    exit 1
}

$utf8WithoutBom = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllText($uprojectPath, $text, $utf8WithoutBom)
Write-Host "[REPAIR] uproject fixed: $summary" -ForegroundColor Yellow
exit 0
