# Moves AI process files out of version control.
# Scope: every .codebuddy and .workbuddy directory inside the repository.
# Default is a dry run, nothing is written. Add -Execute to move files and
# untrack them. Files are archived with their original relative paths.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File Tools\archive_ai_docs.ps1
#   powershell -ExecutionPolicy Bypass -File Tools\archive_ai_docs.ps1 -Execute
#   powershell -ExecutionPolicy Bypass -File Tools\archive_ai_docs.ps1 -Execute -ArchiveRoot "<your-archive-dir>"
#
# Why move instead of delete: the plans still contain ideas that were never
# implemented. See the ADR 0003 document in Docs/Decisions/.

[CmdletBinding()]
param(
    [switch]$Execute,
    [string]$ArchiveRoot
)

$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$repoRoot = $projectRoot
while ($repoRoot -and -not (Test-Path (Join-Path $repoRoot '.git'))) {
    $parent = Split-Path -Parent $repoRoot
    if (-not $parent -or $parent -eq $repoRoot) { $repoRoot = $null; break }
    $repoRoot = $parent
}
if (-not $repoRoot) {
    Write-Host "[FAIL] No .git found above $projectRoot" -ForegroundColor Red
    exit 1
}

if (-not $ArchiveRoot) {
    $ArchiveRoot = Join-Path (Split-Path -Parent $repoRoot) 'CleanSoftTissue_ai_archive'
}
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$targetRoot = Join-Path $ArchiveRoot $stamp

$skipDirs = @('.git', 'Content', 'Plugins', 'Intermediate', 'Saved', 'Binaries', 'DerivedDataCache', '.vs', '.idea', '__pycache__', 'node_modules')

function Find-AiDirs {
    param([string]$Path, [int]$Depth)
    if ($Depth -gt 5) { return }
    foreach ($child in Get-ChildItem -LiteralPath $Path -Directory -Force -ErrorAction SilentlyContinue) {
        if ($skipDirs -contains $child.Name) { continue }
        if ($child.Name -eq '.codebuddy' -or $child.Name -eq '.workbuddy') {
            $child.FullName
            continue
        }
        Find-AiDirs -Path $child.FullName -Depth ($Depth + 1)
    }
}

$aiDirs = @(Find-AiDirs -Path $repoRoot -Depth 0)
if ($aiDirs.Count -eq 0) {
    Write-Host '[PASS] No .codebuddy or .workbuddy directory found, nothing to archive.'
    exit 0
}

Write-Host "Repository : $repoRoot"
Write-Host "Archive to : $targetRoot"
Write-Host ''

$totalTracked = 0
$totalBytes = 0
$rows = @()
foreach ($dir in $aiDirs) {
    $relative = $dir.Substring($repoRoot.Length).TrimStart('\').Replace('\', '/')
    $tracked = @(& git -C $repoRoot ls-files -- $relative)
    $trackedCount = ($tracked | Where-Object { $_ }).Count
    $bytes = (Get-ChildItem -LiteralPath $dir -Recurse -File -Force -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum
    if (-not $bytes) { $bytes = 0 }
    $totalTracked += $trackedCount
    $totalBytes += $bytes
    $rows += [pscustomobject]@{
        Directory   = $relative
        Tracked     = $trackedCount
        SizeMB      = [math]::Round($bytes / 1MB, 1)
        Destination = Join-Path $targetRoot $relative
    }
}

$rows | Format-Table -AutoSize | Out-String -Width 160 | Write-Host
Write-Host ("Total: {0} directory(ies), {1} tracked file(s), {2} MB" -f $rows.Count, $totalTracked, [math]::Round($totalBytes / 1MB, 1))
Write-Host ''

if (-not $Execute) {
    Write-Host 'Dry run only. Nothing changed.' -ForegroundColor Yellow
    Write-Host 'Re-run with -Execute to move these directories and untrack them:' -ForegroundColor Yellow
    Write-Host '  powershell -ExecutionPolicy Bypass -File Tools\archive_ai_docs.ps1 -Execute'
    Write-Host ''
    Write-Host 'Suggested commit message afterwards:'
    Write-Host '  chore(repo): move AI process files out of version control'
    exit 0
}

# ------------------------------------------------------------------ execute
Write-Host 'Moving directories ...'
foreach ($row in $rows) {
    $destination = $row.Destination
    $parent = Split-Path -Parent $destination
    if (-not (Test-Path $parent)) { New-Item -ItemType Directory -Force -Path $parent | Out-Null }
    if (Test-Path $destination) {
        Write-Host ("[FAIL] Destination already exists: {0}" -f $destination) -ForegroundColor Red
        exit 1
    }
    Move-Item -LiteralPath (Join-Path $repoRoot $row.Directory) -Destination $destination -Force
    Write-Host ("  moved {0}" -f $row.Directory)
}

Write-Host 'Untracking from git ...'
foreach ($row in $rows) {
    & git -C $repoRoot rm -r -q --cached --ignore-unmatch -- $row.Directory
    if ($LASTEXITCODE -ne 0) {
        Write-Host ("[FAIL] git rm --cached failed for {0}" -f $row.Directory) -ForegroundColor Red
        exit 1
    }
    Write-Host ("  untracked {0}" -f $row.Directory)
}

Write-Host 'Updating .gitignore ...'
$gitignorePath = Join-Path $repoRoot '.gitignore'
$gitignore = if (Test-Path $gitignorePath) { Get-Content $gitignorePath -Raw } else { '' }
if ($gitignore -notmatch '(?m)^\.codebuddy/\*$') {
    $block = @(
        ''
        '# ---- AI tool directories: ignore everything, whitelist declarative config ----'
        '.workbuddy/'
        '.codebuddy/*'
        '!.codebuddy/rules/'
        '.agents/*'
        '!.agents/rules/'
        '!.agents/skills/'
        '.agents/handoff/'
    ) -join "`r`n"
    Add-Content -Path $gitignorePath -Value $block -NoNewline
    Write-Host '  appended ignore rules'
} else {
    Write-Host '  ignore rules already present'
}

Write-Host ''
Write-Host '[OK] Archive finished.' -ForegroundColor Green
Write-Host ("     Files: {0}" -f $targetRoot)
Write-Host '     Next: review with git status, then commit.'
Write-Host '     Next: run Tools\migrate_flatten.ps1 (dry run) after this commit.'
exit 0
