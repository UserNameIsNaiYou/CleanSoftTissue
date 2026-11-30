# Invoke-CodeBuddy.ps1 - thin dispatcher from Antigravity to CodeBuddy.
#
# Usage (short task, JSON result on stdout):
#   powershell -ExecutionPolicy Bypass -File Tools\Invoke-CodeBuddy.ps1 -TaskFile <utf8-task.txt>
#
# Usage (long task, background session + handoff folder):
#   powershell -ExecutionPolicy Bypass -File Tools\Invoke-CodeBuddy.ps1 -TaskFile <utf8-task.txt> -Background -TaskId <task-id>
#
# Long tasks write .agents\handoff\<task-id>\task.md (UTF-8 no BOM) and expect
# CodeBuddy to drop result.md next to it when done.
#
# Safety rules baked in (see Docs\grill-me\Plan_AntigravityToCodeBuddyDelegation.md):
#   - permission mode is always acceptEdits, never -y or bypassPermissions
#   - refuses to start while another CodeBuddy session is active (codebuddy ps)
#   - never runs git commit
#
# This file must stay pure ASCII: Windows PowerShell 5.1 decodes BOM-less
# scripts as GBK and any non-ASCII byte breaks parsing.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$TaskFile,

    [switch]$Background,

    [string]$TaskId
)

$ErrorActionPreference = 'Stop'

# Locate the repository root: this script lives in Tools\ at the root.
$repoRoot = Split-Path -Parent $PSScriptRoot

# Locate the CLI. Prefer codebuddy.cmd because the default PowerShell execution
# policy blocks the global npm shim codebuddy.ps1 (PSSecurityException).
$cli = Get-Command codebuddy.cmd -ErrorAction SilentlyContinue
if (-not $cli) { $cli = Get-Command codebuddy.exe -ErrorAction SilentlyContinue }
if (-not $cli) {
    Write-Error 'codebuddy.cmd / codebuddy.exe not found in PATH, install the CodeBuddy CLI first'
    exit 1
}
$cliPath = $cli.Source

# Read the task text (UTF-8 expected, per the delegation rules).
if (-not (Test-Path $TaskFile)) {
    Write-Error "Task file not found: $TaskFile"
    exit 1
}
$taskText = Get-Content $TaskFile -Raw -Encoding UTF8
if (-not $taskText.Trim()) {
    Write-Error "Task file is empty: $TaskFile"
    exit 1
}

# Concurrency guard: heuristic scan of `codebuddy ps`, header lines filtered.
$psOutput = @(& $cliPath ps 2>$null)
$activeSessions = @($psOutput | Where-Object {
    ($_ -match '\S') -and ($_ -notmatch '^(Name|Task|ID|Session|Status|Sandbox|\s*-+)')
})
if ($activeSessions.Count -gt 0) {
    Write-Host 'Active CodeBuddy session(s) detected, refusing to start a second writer:'
    $activeSessions | ForEach-Object { Write-Host "  $_" }
    Write-Host 'Close or kill it first (codebuddy ps, codebuddy kill).'
    exit 2
}

if ($Background) {
    if (-not $TaskId) {
        Write-Error '-TaskId is required with -Background (used as session name and handoff folder)'
        exit 1
    }

    # Handoff folder + task.md written as UTF-8 without BOM.
    $handoffDir = Join-Path $repoRoot ".agents\handoff\$TaskId"
    New-Item -ItemType Directory -Force -Path $handoffDir | Out-Null
    $taskCopy = Join-Path $handoffDir 'task.md'
    [System.IO.File]::WriteAllText($taskCopy, $taskText, (New-Object System.Text.UTF8Encoding($false)))

    $bgPrompt = "Read the task file .agents/handoff/$TaskId/task.md and execute it. " +
        'Follow AGENTS.md and the permission gate in Docs/Architecture/prototype_permissions.yaml. ' +
        "When finished, write a summary of changes and build results to .agents/handoff/$TaskId/result.md."

    Write-Host "Starting background CodeBuddy session: $TaskId"
    Write-Host "Handoff folder: $handoffDir"
    & $cliPath --bg --name $TaskId -p $bgPrompt --permission-mode acceptEdits
    if ($LASTEXITCODE -ne 0) {
        Write-Error "codebuddy --bg failed with exit code $LASTEXITCODE"
        exit $LASTEXITCODE
    }
    Write-Host "Session started. Poll 'codebuddy logs $TaskId' for progress, result lands in result.md."
    exit 0
}

# Short task: pipe the UTF-8 task text through stdin, keep JSON output intact.
$prevOutputEncoding = [Console]::OutputEncoding
[Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false)
$OutputEncoding = [Console]::OutputEncoding
try {
    $taskText | & $cliPath -p --output-format json --permission-mode acceptEdits
    if ($LASTEXITCODE -ne 0) {
        Write-Error "codebuddy -p failed with exit code $LASTEXITCODE"
        exit $LASTEXITCODE
    }
} finally {
    [Console]::OutputEncoding = $prevOutputEncoding
}
