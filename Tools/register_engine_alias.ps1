# Register the shared CleanSoftTissue engine alias for the current user.
# The engine keeps only one registration per engine root and deletes the others
# (DesktopPlatformWindows::EnumerateEngineInstallations), and which one survives
# is not predictable. Keeping the alias as the only entry for that root is what
# makes UnrealVersionSelector write the portable CSTEngine58 instead of a machine
# GUID, so the committed .uproject stays usable on every machine.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File Tools\register_engine_alias.ps1 -EngineRoot "<engine-root>"
#   powershell -ExecutionPolicy Bypass -File Tools\register_engine_alias.ps1 -DryRun
#
# The engine root differs on every machine, so pass it as an argument instead of
# committing a literal path. The user environment variable UE_ENGINE_DIR is used
# when -EngineRoot is omitted.
#
# Exit code 0 = alias registered, 1 = registration failed.

[CmdletBinding()]
param(
    [string]$EngineRoot = $env:UE_ENGINE_DIR,
    [string]$Alias = 'CSTEngine58',
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'

# Compare registry paths in one shape: forward slashes, no trailing separator.
function ConvertTo-ComparablePath([string]$Path) {
    if (-not $Path) { return '' }
    return $Path.Replace('\', '/').TrimEnd('/')
}

if (-not $EngineRoot) {
    Write-Host '[FAIL] No engine root given and UE_ENGINE_DIR is empty' -ForegroundColor Red
    exit 1
}

$EngineRoot = ConvertTo-ComparablePath $EngineRoot
$buildBat = Join-Path ($EngineRoot.Replace('/', '\')) 'Engine\Build\BatchFiles\Build.bat'
if (-not (Test-Path $buildBat)) {
    Write-Host "[FAIL] Not an Unreal Engine root: $EngineRoot" -ForegroundColor Red
    exit 1
}

$registryKey = 'HKCU:\Software\Epic Games\Unreal Engine\Builds'
if (-not (Test-Path $registryKey)) {
    if ($DryRun) {
        Write-Host "[DRYRUN] would create $registryKey" -ForegroundColor Yellow
    } else {
        New-Item -Path $registryKey -Force | Out-Null
    }
}

# Collect every other registration that points at the same engine root.
$removed = @()
$settings = $null
try { $settings = Get-ItemProperty -Path $registryKey -ErrorAction Stop } catch { $settings = $null }
if ($settings) {
    foreach ($property in $settings.PSObject.Properties) {
        if ($property.Name -like 'PS*') { continue }
        if ($property.Name -eq $Alias) { continue }
        if ((ConvertTo-ComparablePath $property.Value) -ne $EngineRoot) { continue }
        $removed += $property.Name
    }
}
foreach ($name in $removed) {
    if ($DryRun) {
        Write-Host "[DRYRUN] would remove duplicate registration $name" -ForegroundColor Yellow
    } else {
        Remove-ItemProperty -Path $registryKey -Name $name -Force
        Write-Host "[REMOVE] duplicate registration $name" -ForegroundColor Yellow
    }
}

if ($DryRun) {
    Write-Host "[DRYRUN] would set $Alias = $EngineRoot" -ForegroundColor Yellow
    exit 0
}

New-ItemProperty -Path $registryKey -Name $Alias -Value $EngineRoot -PropertyType String -Force | Out-Null

$stored = $null
try { $stored = (Get-ItemProperty -Path $registryKey -Name $Alias -ErrorAction Stop).$Alias } catch { $stored = $null }
if ((ConvertTo-ComparablePath $stored) -ne $EngineRoot) {
    Write-Host "[FAIL] Could not store $Alias under $registryKey" -ForegroundColor Red
    exit 1
}

Write-Host "[OK] $Alias = $stored" -ForegroundColor Green
exit 0
