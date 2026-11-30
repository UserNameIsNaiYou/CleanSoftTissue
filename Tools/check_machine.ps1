# CleanSoftTissue repository guard.
# Scans tracked files for machine specific content and verifies that this machine
# is wired to the shared engine alias. Safe to run at any time, no writes.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File Tools\check_machine.ps1
#   powershell -ExecutionPolicy Bypass -File Tools\check_machine.ps1 -Quick
#
# Exit code 0 = all checks passed, 1 = at least one failure.

[CmdletBinding()]
param(
    [switch]$Quick
)

$ErrorActionPreference = 'Stop'

$script:FailCount = 0
$script:WarnCount = 0

function Write-Pass([string]$Message) { Write-Host "[PASS] $Message" -ForegroundColor Green }
function Write-Fail([string]$Message) { Write-Host "[FAIL] $Message" -ForegroundColor Red; $script:FailCount++ }
function Write-Warn([string]$Message) { Write-Host "[WARN] $Message" -ForegroundColor Yellow; $script:WarnCount++ }

function Get-TrackedFiles {
    param([string]$RepoRoot)
    $raw = & git -C $RepoRoot ls-files -z 2>$null
    if (-not $raw) { return @() }
    return ($raw -join "`n") -split "`0" | Where-Object { $_ }
}

# Repository root holds .git and Tools, the UE project lives in Game\.
# The fallbacks keep this script usable before the layout migration.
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

$projectRoot = Join-Path $repoRoot 'Game'
if (-not (Test-Path (Join-Path $projectRoot 'CleanSoftTissue.uproject'))) {
    $projectRoot = Join-Path $repoRoot 'Game\CleanSoftTissue'
}
if (-not (Test-Path (Join-Path $projectRoot 'CleanSoftTissue.uproject'))) {
    $projectRoot = $repoRoot
}

$uprojectPath = Join-Path $projectRoot 'CleanSoftTissue.uproject'
$alias = 'CSTEngine58'

# Paths from git are repo relative. Normalize them to project relative so the
# same rules apply before and after the flat migration.
$projectPrefix = $projectRoot.Substring($repoRoot.Length).TrimStart('\').Replace('\', '/')
if ($projectPrefix) { $projectPrefix = $projectPrefix + '/' }
function Get-ProjectPath([string]$Path) {
    if ($projectPrefix -and $Path.StartsWith($projectPrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
        return $Path.Substring($projectPrefix.Length)
    }
    return $Path
}

Write-Host "Repository guard, root: $repoRoot"
Write-Host ''

# ---------------------------------------------------------------- git and lfs
if (-not (Test-Path (Join-Path $repoRoot '.git'))) {
    Write-Fail "No .git in $repoRoot"
    exit 1
}
Write-Pass 'git repository found'

& git -C $repoRoot lfs version *> $null
if ($LASTEXITCODE -ne 0) {
    Write-Fail 'git-lfs is not installed, LFS assets will not resolve'
} else {
    Write-Pass 'git-lfs available'
}

# --------------------------------------------------------------- engine alias
if (-not (Test-Path $uprojectPath)) {
    Write-Fail "Missing $uprojectPath"
} else {
    $uproject = Get-Content $uprojectPath -Raw
    if ($uproject -match '"EngineAssociation"\s*:\s*"([^"]*)"') {
        $association = $Matches[1]
        if ($association -eq $alias) {
            Write-Pass "uproject EngineAssociation is $alias"
        } elseif ($association -match '^\{[0-9A-Fa-f-]+\}$') {
            Write-Fail "uproject EngineAssociation is a machine GUID ($association), expected $alias"
        } elseif ($association -eq '') {
            Write-Fail "uproject EngineAssociation is empty, expected $alias"
        } else {
            Write-Fail "uproject EngineAssociation is '$association', expected $alias"
        }
    } else {
        Write-Fail 'uproject has no EngineAssociation field'
    }
}

# UnrealVersionSelector can rewrite the project file as UTF-16, which
# UnrealBuildTool cannot parse. The full encoding scan below covers the whole
# repository, this byte check keeps -Quick honest for the pre-commit hook.
if ($Quick -and (Test-Path $uprojectPath)) {
    $head = [System.IO.File]::ReadAllBytes($uprojectPath)
    $hasUtf16Mark = $head.Length -ge 2 -and (
        ($head[0] -eq 0xFF -and $head[1] -eq 0xFE) -or
        ($head[0] -eq 0xFE -and $head[1] -eq 0xFF)
    )
    if ($hasUtf16Mark) {
        Write-Fail 'uproject is UTF-16 encoded, run Tools\ensure_project_file.ps1'
    } else {
        Write-Pass 'uproject is not UTF-16 encoded'
    }
}

$registryKey = 'HKCU:\Software\Epic Games\Unreal Engine\Builds'
$registered = $null
try { $registered = (Get-ItemProperty -Path $registryKey -Name $alias -ErrorAction Stop).$alias } catch { $registered = $null }
if (-not $registered) {
    Write-Fail "Engine alias $alias is not registered, run Tools\setup_machine.bat"
} else {
    $buildBat = Join-Path $registered 'Engine\Build\BatchFiles\Build.bat'
    if (Test-Path $buildBat) {
        Write-Pass "Engine alias $alias -> $registered"
    } else {
        Write-Fail "Engine alias $alias points to $registered but Engine\Build\BatchFiles\Build.bat is missing"
    }
}

# The engine deletes every registration of an engine root except one, and the
# survivor is not predictable, so a duplicate entry means the alias can vanish on
# the next UnrealVersionSelector run.
if ($registered) {
    $aliasPath = ([string]$registered).Replace('\', '/').TrimEnd('/')
    $duplicates = @()
    try {
        $settings = Get-ItemProperty -Path $registryKey -ErrorAction Stop
        foreach ($property in $settings.PSObject.Properties) {
            if ($property.Name -like 'PS*' -or $property.Name -eq $alias) { continue }
            if (([string]$property.Value).Replace('\', '/').TrimEnd('/') -eq $aliasPath) { $duplicates += $property.Name }
        }
    } catch {
        $duplicates = @()
    }
    if ($duplicates.Count -gt 0) {
        Write-Fail "Engine root registered $($duplicates.Count + 1) times ($alias, $($duplicates -join ', ')), run Tools\setup_machine.bat"
    } else {
        Write-Pass 'Engine root registered once, as the alias'
    }
}

if (-not $env:UE_ENGINE_DIR) {
    Write-Warn 'UE_ENGINE_DIR is not visible in this shell, open a new terminal after setup_machine'
} elseif ($registered -and (($env:UE_ENGINE_DIR -replace '/', '\').TrimEnd('\') -ne ($registered -replace '/', '\').TrimEnd('\'))) {
    Write-Warn "UE_ENGINE_DIR ($env:UE_ENGINE_DIR) differs from alias target ($registered)"
}

# ------------------------------------------------------------- tracked layout
$tracked = Get-TrackedFiles -RepoRoot $repoRoot
Write-Pass ("tracked files: {0}" -f $tracked.Count)

if (Test-Path (Join-Path $repoRoot 'Game\CleanSoftTissue')) {
    Write-Warn 'Layout migration not applied yet, Game\CleanSoftTissue still exists'
} elseif (Test-Path (Join-Path $repoRoot 'Game\CleanSoftTissue.uproject')) {
    Write-Pass 'UE project is at Game\CleanSoftTissue.uproject'
} else {
    Write-Fail 'Missing Game\CleanSoftTissue.uproject'
}
foreach ($dirName in @('Docs', 'Tools')) {
    if (Test-Path (Join-Path $repoRoot $dirName)) {
        Write-Pass "$dirName is at repository root"
    } elseif (Test-Path (Join-Path $projectRoot $dirName)) {
        Write-Warn "$dirName still lives under the project directory, migration pending"
    }
}

$aiTracked = $tracked | Where-Object { (Get-ProjectPath $_) -match '(^|/)\.(codebuddy|workbuddy)/' }
if ($aiTracked) {
    Write-Warn ("{0} AI process files still tracked, see Tools\archive_ai_docs.ps1" -f $aiTracked.Count)
} else {
    Write-Pass 'no AI process files tracked'
}

# Optional: the CodeBuddy CLI is only needed on machines that execute delegated
# coding tasks (see Tools\Invoke-CodeBuddy.ps1), so a missing CLI is a warning.
$codebuddyCli = Get-Command codebuddy.cmd -ErrorAction SilentlyContinue
if (-not $codebuddyCli) { $codebuddyCli = Get-Command codebuddy.exe -ErrorAction SilentlyContinue }
if ($codebuddyCli) {
    Write-Pass ("CodeBuddy CLI available: {0}" -f $codebuddyCli.Source)
} else {
    Write-Warn 'CodeBuddy CLI not found in PATH, delegation to CodeBuddy unavailable on this machine'
}

# --------------------------------------------------- machine paths in code
# Scope: code, config and build scripts. Plugins and Docs are handled separately.
$codeExtensions = '\.(cs|h|cpp|py|bat|ps1|ini|json|yaml|yml|uproject|uplugin|lua|cmd|sh)$'
$codeFiles = $tracked | Where-Object {
    $rel = Get-ProjectPath $_
    $rel -match $codeExtensions -and
    $rel -notmatch '^Plugins/' -and
    $rel -notmatch '^Docs/'
}
$drivePattern = '[A-Za-z]:(\\|/(?!/))'
$driveHits = @()
foreach ($file in $codeFiles) {
    $full = Join-Path $repoRoot $file
    if (-not (Test-Path $full)) { continue }
    $found = Select-String -Path $full -Pattern $drivePattern -AllMatches -ErrorAction SilentlyContinue |
        Where-Object {
            $line = $_.Line
            # Registry paths and batch variable substitutions look like drive paths.
            $line -notmatch '(?i)\b(HKCU|HKLM|HKEY_[A-Z_]+):\\' -and
            $line -notmatch '%[A-Za-z_][A-Za-z0-9_]*:\\='
        }
    if ($found) { $driveHits += $found }
}
if ($driveHits.Count -eq 0) {
    Write-Pass 'no drive letter path in code, config or tools'
} else {
    foreach ($hit in ($driveHits | Select-Object -First 10)) {
        $relative = $hit.Path
        if ($relative.StartsWith($repoRoot)) { $relative = $relative.Substring($repoRoot.Length).TrimStart('\') }
        Write-Fail ("machine path {0}:{1}: {2}" -f $relative, $hit.LineNumber, $hit.Line.Trim())
    }
    if ($driveHits.Count -gt 10) { Write-Fail ("... and {0} more machine paths" -f ($driveHits.Count - 10)) }
}

# Docs are allowed to quote evidence, report only.
$docFiles = $tracked | Where-Object { (Get-ProjectPath $_) -match '\.(md|txt)$' }
$docHits = @()
foreach ($file in $docFiles) {
    $full = Join-Path $repoRoot $file
    if (-not (Test-Path $full)) { continue }
    $found = Select-String -Path $full -Pattern $drivePattern -AllMatches -ErrorAction SilentlyContinue
    if ($found) { $docHits += $found }
}
if ($docHits.Count -gt 0) {
    Write-Warn ("{0} documentation lines contain drive letter paths (informational)" -f $docHits.Count)
}

# ------------------------------------------------ UnLua UBT plugin fallback
$props = Join-Path $projectRoot 'Plugins\UnLua\Source\UnLuaDefaultParamCollectorUbtPlugin\UnLuaDefaultParamCollectorUbtPlugin.ubtplugin.csproj.props'
if (Test-Path $props) {
    $propsText = Get-Content $props -Raw
    if ($propsText -match [regex]::Escape('$(UE_ENGINE_DIR)')) {
        Write-Pass 'UnLua UBT props fallback uses UE_ENGINE_DIR'
    } elseif ($propsText -match $drivePattern) {
        Write-Fail 'UnLua UBT props fallback still hardcodes a machine path, see Docs\Repo\EngineAssociationDiff.md'
    } else {
        Write-Warn 'UnLua UBT props fallback is neither machine path nor UE_ENGINE_DIR'
    }
} else {
    Write-Warn 'UnLua UBT props not found, skipping'
}

# ------------------------------------------------------------ lfs pointers
$lfsPatterns = @('Content/Art/frames/', 'Content/Art/icons/')
$pointerCount = 0
foreach ($file in ($tracked | Where-Object { $p = Get-ProjectPath $_; $lfsPatterns | Where-Object { $p.StartsWith($_) } })) {
    $full = Join-Path $repoRoot $file
    if (-not (Test-Path $full)) { continue }
    $item = Get-Item $full
    if ($item.Length -lt 1024) {
        $head = Get-Content $full -TotalCount 1 -ErrorAction SilentlyContinue
        if ($head -like 'version https://git-lfs*') { $pointerCount++ }
    }
}
if ($pointerCount -eq 0) {
    Write-Pass 'LFS assets are real files, not pointers'
} else {
    Write-Fail ("{0} LFS assets are unresolved pointers, run git lfs pull" -f $pointerCount)
}

# -------------------------------------------------- encoding and line endings
if ($Quick) {
    Write-Pass 'encoding scan skipped (-Quick)'
} else {
    $scanExtensions = '\.(cs|h|cpp|py|bat|ps1|ini|json|yaml|yml|uproject|uplugin|lua|md|txt|cmd|sh)$'
    $scanFiles = $tracked | Where-Object { $rel = Get-ProjectPath $_; $rel -match $scanExtensions -and $rel -notmatch '^Plugins/' }
    $utf16 = @()
    $mixedEol = @()
    foreach ($file in $scanFiles) {
        $full = Join-Path $repoRoot $file
        if (-not (Test-Path $full)) { continue }
        $item = Get-Item $full
        if ($item.Length -gt 4MB -or $item.Length -eq 0) { continue }
        $bytes = [System.IO.File]::ReadAllBytes($full)
        if ($bytes.Length -ge 2) {
            if (($bytes[0] -eq 0xFF -and $bytes[1] -eq 0xFE) -or ($bytes[0] -eq 0xFE -and $bytes[1] -eq 0xFF)) {
                $utf16 += $file
                continue
            }
        }
        $text = [System.Text.Encoding]::UTF8.GetString($bytes)
        $crlf = ([regex]::Matches($text, "`r`n")).Count
        $bareLf = ([regex]::Matches($text, "(?<!`r)`n")).Count
        if ($crlf -gt 0 -and $bareLf -gt 0) { $mixedEol += "$file (crlf=$crlf lf=$bareLf)" }
    }
    if ($utf16.Count -eq 0) {
        Write-Pass 'no UTF-16 encoded text files'
    } else {
        foreach ($file in ($utf16 | Select-Object -First 10)) { Write-Fail "UTF-16 encoding: $file" }
    }
    if ($mixedEol.Count -eq 0) {
        Write-Pass 'no mixed line endings'
    } else {
        Write-Warn ("{0} files mix CRLF and LF" -f $mixedEol.Count)
        foreach ($line in ($mixedEol | Select-Object -First 10)) { Write-Warn $line }
    }
}

# -------------------------------------------------------------------- summary
Write-Host ''
Write-Host ("Summary: {0} failure(s), {1} warning(s)" -f $script:FailCount, $script:WarnCount)
if ($script:FailCount -gt 0) {
    Write-Host 'Repository guard FAILED.' -ForegroundColor Red
    exit 1
}
Write-Host 'Repository guard PASSED.' -ForegroundColor Green
exit 0
