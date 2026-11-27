# Step 1 of the repository layout migration.
# Target layout: repository root holds Docs, Tools and config files; the UE
# project lives one level down in a single Game\ directory.
#
#   Game\CleanSoftTissue\Docs      -> <repo>\Docs
#   Game\CleanSoftTissue\Tools     -> <repo>\Tools
#   Game\CleanSoftTissue\.editorconfig -> <repo>\.editorconfig
#   Game\CleanSoftTissue\<rest>    -> Game\<rest>
#
# Default is a dry run. Nothing is moved, staged or committed without -Execute.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File Tools\migrate_flatten.ps1
#   powershell -ExecutionPolicy Bypass -File Tools\migrate_flatten.ps1 -Execute
#
# Prerequisites, see Docs\Repo\FlattenRunbook.md:
#   - Tools\archive_ai_docs.ps1 -Execute already committed
#   - editor, Visual Studio and any tool holding Binaries are closed
#   - git status is clean
#
# Rollback: the script creates branch and tag backup/pre-flatten-<timestamp>.

[CmdletBinding()]
param(
    [switch]$Execute,
    [switch]$AllowDirty
)

$ErrorActionPreference = 'Stop'

$repoRoot = $PSScriptRoot
while ($repoRoot -and -not (Test-Path (Join-Path $repoRoot '.git'))) {
    $parent = Split-Path -Parent $repoRoot
    if (-not $parent -or $parent -eq $repoRoot) { $repoRoot = $null; break }
    $repoRoot = $parent
}
if (-not $repoRoot) {
    Write-Host "[FAIL] No .git found above $PSScriptRoot" -ForegroundColor Red
    exit 1
}

$projectRoot = Join-Path $repoRoot 'Game\CleanSoftTissue'
if (-not (Test-Path $projectRoot)) {
    if (Test-Path (Join-Path $repoRoot 'Game\CleanSoftTissue.uproject')) {
        Write-Host '[PASS] Layout migration already applied, nothing to do.'
        exit 0
    }
    Write-Host '[FAIL] Neither Game\CleanSoftTissue nor Game\CleanSoftTissue.uproject exists.' -ForegroundColor Red
    exit 1
}

$gameDir = Join-Path $repoRoot 'Game'
$nestingPath = 'Game/CleanSoftTissue'
$repoLevelNames = @('Docs', 'Tools', '.editorconfig')
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'

Write-Host "Repository root : $repoRoot"
Write-Host "Project root    : $projectRoot"
Write-Host "Nesting         : $nestingPath"
Write-Host ''

# ------------------------------------------------------------ move plan
$children = @(Get-ChildItem -LiteralPath $projectRoot -Force)
$plan = @()
$collisions = @()
$skipped = @()
$trackedTotal = 0
$archivedPending = @()
foreach ($child in $children) {
    if ($child.Name -eq '.codebuddy' -or $child.Name -eq '.workbuddy') {
        $archivedPending += $child.Name
        continue
    }
    if ($repoLevelNames -contains $child.Name) {
        $target = Join-Path $repoRoot $child.Name
    } else {
        $target = Join-Path $gameDir $child.Name
    }
    $relativeChild = "$nestingPath/$($child.Name)"
    $tracked = @(& git -C $repoRoot ls-files -- $relativeChild | Where-Object { $_ })
    if ($child.PSIsContainer) {
        $bytes = (Get-ChildItem -LiteralPath $child.FullName -Recurse -File -Force -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum
    } else {
        $bytes = $child.Length
    }
    if (-not $bytes) { $bytes = 0 }
    $trackedTotal += $tracked.Count
    if (Test-Path $target) {
        # A previous interrupted run can leave an empty shell behind while the
        # real content already sits at the target. Treat that as done.
        $remainingFiles = @(Get-ChildItem -LiteralPath $child.FullName -Recurse -File -Force -ErrorAction SilentlyContinue)
        if ($child.PSIsContainer -and $remainingFiles.Count -eq 0) {
            $skipped += $child.Name
            continue
        }
        $collisions += $child.Name
    }
    $plan += [pscustomobject]@{
        Name    = $child.Name
        To      = if ($repoLevelNames -contains $child.Name) { '<repo>' } else { 'Game' }
        Tracked = $tracked.Count
        SizeMB  = [math]::Round($bytes / 1MB, 1)
        Mode    = 'fs move'
        Target  = $target
    }
}

$plan | Sort-Object To, Name | Format-Table -AutoSize | Out-String -Width 160 | Write-Host
Write-Host ("To move: {0} entries, {1} tracked files" -f $plan.Count, $trackedTotal)
Write-Host ''

if ($archivedPending.Count -gt 0) {
    Write-Host ('[FAIL] Not archived yet: ' + ($archivedPending -join ', ')) -ForegroundColor Red
    Write-Host '       Run Tools\archive_ai_docs.ps1 -Execute and commit first.' -ForegroundColor Red
    exit 1
}
if ($skipped.Count -gt 0) {
    Write-Host ('[WARN] Already empty at the target, skipped: ' + ($skipped -join ', ')) -ForegroundColor Yellow
}
if ($collisions.Count -gt 0) {
    Write-Host ('[FAIL] Target already exists for: ' + ($collisions -join ', ')) -ForegroundColor Red
    exit 1
}

# ---------------------------------------------------------- rewrite plan
$rewrites = @(
    @{ File = '.gitignore';   Old = 'Game/CleanSoftTissue/'; New = 'Game/' },
    @{ File = '.gitattributes'; Old = 'Game/CleanSoftTissue/'; New = 'Game/' },
    @{ File = 'AGENTS.md';    Old = 'Game/CleanSoftTissue/Source/'; New = 'Game/Source/' },
    @{ File = 'AGENTS.md';    Old = 'Game/CleanSoftTissue/Plugins/'; New = 'Game/Plugins/' },
    @{ File = 'AGENTS.md';    Old = 'Game/CleanSoftTissue/Docs/'; New = 'Docs/' },
    @{ File = 'AGENTS.md';    Old = 'Game/CleanSoftTissue/Tools/'; New = 'Tools/' },
    @{ File = 'AGENTS.md';    Old = 'Game/CleanSoftTissue/'; New = 'Game/' },
    @{ File = 'AGENTS.md';    Old = 'Game\CleanSoftTissue\'; New = 'Game\' },
    @{ File = 'Game/Scripts/gen_monster_csv.py'; Old = 'os.path.join(os.path.dirname(__file__), "..", "..")'; New = 'os.path.join(os.path.dirname(__file__), "..")' },
    @{ File = 'Game/Scripts/gen_monster_csv.py'; Old = 'os.path.join(ROOT, "CleanSoftTissue", '; New = 'os.path.join(ROOT, ' },
    @{ File = 'Docs/Architecture/architecture_board.py'; Old = 'PROJECT_DIR = SCRIPT_DIR.parent.parent'; New = "REPO_DIR = SCRIPT_DIR.parent.parent`r`nPROJECT_DIR = REPO_DIR / `"Game`"" }
)

Write-Host 'Rule rewrites (after the move, relative to repository root):'
$rewritePlan = @()
foreach ($rule in $rewrites) {
    $full = Join-Path $repoRoot $rule.File
    if (-not (Test-Path $full)) {
        $inProject = Join-Path $projectRoot $rule.File.Replace('Game/', '')
        if (Test-Path $inProject) { $full = $inProject }
    }
    if (-not (Test-Path $full)) {
        Write-Host ("  [skip] {0} not found" -f $rule.File)
        continue
    }
    $count = ([regex]::Matches([System.IO.File]::ReadAllText($full), [regex]::Escape($rule.Old))).Count
    $rewritePlan += [pscustomobject]@{ File = $rule.File; Occurrences = $count }
}
$rewritePlan | Format-Table -AutoSize | Out-String -Width 160 | Write-Host

$leftovers = @(Get-ChildItem -LiteralPath $gameDir -Force | Where-Object { $_.FullName -ne $projectRoot } | Select-Object -ExpandProperty Name)
if ($leftovers.Count -gt 0) {
    Write-Host ('[WARN] Content outside the project directory under Game\: ' + ($leftovers -join ', ')) -ForegroundColor Yellow
    Write-Host '       Not tracked, the script will not touch it. Move or delete it by hand.' -ForegroundColor Yellow
    Write-Host ''
}

$dirty = @(& git -C $repoRoot status --porcelain | Where-Object { $_ })
if ($dirty.Count -gt 0) {
    Write-Host ("[WARN] Working tree has {0} uncommitted change(s)." -f $dirty.Count) -ForegroundColor Yellow
    foreach ($line in ($dirty | Select-Object -First 10)) { Write-Host "       $line" -ForegroundColor Yellow }
    Write-Host ''
}

if (-not $Execute) {
    Write-Host 'Dry run only. Nothing changed.' -ForegroundColor Yellow
    Write-Host 'When the plan above looks right, run:' -ForegroundColor Yellow
    Write-Host '  powershell -ExecutionPolicy Bypass -File Tools\migrate_flatten.ps1 -Execute'
    exit 0
}

# ------------------------------------------------------------------ execute
if ($dirty.Count -gt 0 -and -not $AllowDirty) {
    Write-Host '[FAIL] Commit or stash the working tree first, or pass -AllowDirty.' -ForegroundColor Red
    exit 1
}

$backupBranch = "backup/pre-flatten-$stamp"
& git -C $repoRoot branch $backupBranch
if ($LASTEXITCODE -ne 0) {
    Write-Host "[FAIL] Could not create backup branch $backupBranch" -ForegroundColor Red
    exit 1
}
& git -C $repoRoot tag "pre-flatten-$stamp"
Write-Host "[OK] Rollback point: branch $backupBranch, tag pre-flatten-$stamp" -ForegroundColor Green

# A directory can be locked by an editor or a watcher, which makes renaming the
# directory itself fail with "access denied" even though its children can move.
# Moving children one by one works in that case; git detects renames on add.
function Move-Entry {
    param([string]$Source, [string]$Target)
    if (Test-Path -LiteralPath $Target) { throw "Target already exists: $Target" }
    if (-not (Test-Path -LiteralPath $Source -PathType Container)) {
        Move-Item -LiteralPath $Source -Destination $Target -Force
        return
    }
    New-Item -ItemType Directory -Path $Target -Force | Out-Null
    foreach ($child in Get-ChildItem -LiteralPath $Source -Force) {
        Move-Item -LiteralPath $child.FullName -Destination (Join-Path $Target $child.Name) -Force
    }
    try {
        Remove-Item -LiteralPath $Source -Force -Recurse -ErrorAction Stop
    } catch {
        Write-Host ("  [WARN] could not remove {0}, a process still holds it" -f $Source) -ForegroundColor Yellow
    }
}

Write-Host 'Moving entries ...'
foreach ($item in $plan) {
    $source = Join-Path $projectRoot $item.Name
    try {
        Move-Entry -Source $source -Target $item.Target
    } catch {
        Write-Host ("[FAIL] move failed for {0}: {1}" -f $item.Name, $_.Exception.Message) -ForegroundColor Red
        exit 1
    }
    Write-Host ("  moved {0} -> {1}" -f $item.Name, $item.To)
}

Write-Host 'Rewriting path prefixes ...'
foreach ($rule in $rewrites) {
    $full = Join-Path $repoRoot $rule.File
    if (-not (Test-Path $full)) { continue }
    $text = [System.IO.File]::ReadAllText($full)
    if (-not $text.Contains($rule.Old)) { continue }
    $count = ([regex]::Matches($text, [regex]::Escape($rule.Old))).Count
    $text = $text.Replace($rule.Old, $rule.New)
    [System.IO.File]::WriteAllText($full, $text, (New-Object System.Text.UTF8Encoding($false)))
    Write-Host ("  {0}: {1} occurrence(s)" -f $rule.File, $count)
}

$utf16Bak = Join-Path $gameDir 'CleanSoftTissue.uproject.utf16.bak'
if (Test-Path $utf16Bak) {
    & git -C $repoRoot rm -q -- 'Game/CleanSoftTissue.uproject.utf16.bak'
    Write-Host '  removed Game/CleanSoftTissue.uproject.utf16.bak'
}

Write-Host 'Updating .gitignore for AI tool directories ...'
$gitignorePath = Join-Path $repoRoot '.gitignore'
$gitignore = Get-Content $gitignorePath -Raw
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
    Write-Host '  appended tool directory rules'
} else {
    Write-Host '  tool directory rules already present'
}

# Remove the now empty nested directory if the project move left nothing behind.
if ((Test-Path $projectRoot) -and -not (Get-ChildItem -LiteralPath $projectRoot -Force)) {
    Remove-Item -LiteralPath $projectRoot -Force
    Write-Host '  removed empty Game\CleanSoftTissue'
}

& git -C $repoRoot add -A
Write-Host ''
Write-Host '[OK] Layout migration applied and staged.' -ForegroundColor Green
Write-Host '     Review:  git status --short'
Write-Host '     Commit:  git commit -m "chore(repo): flatten nested layout into repo root + single Game/ layer"'
Write-Host '     Verify:  Tools\build.bat'
Write-Host "     Rollback: git checkout pre-flatten-$stamp"
exit 0
