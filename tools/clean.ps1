<#
Deletes generated files that can be made again: logs and screenshots, caches and loose test builds.
By default it only SHOWS what it would delete (dry run). To really delete, pass -Apply.

Groups (with none given, all three are used):
  -Logs        .log, .png and bench_* files in logs\, first_run.log, the .log files in port\out\build\*\logs
               and the frame dumps logs\vk_dump*
  -Caches      __pycache__ in tools\ and tests\, .pytest_cache, launcher\bin|obj and tests\launcher\bin|obj
  -TestBuilds  build\tests-native, build\tests-vulkan, build\vulkan-game, build\vulkan-main

Never touches: .tools\, game\, artifacts\, build\vulkan-m2, build\vulkan-m3-runtime (the shader translator and the
Vulkan cache under development), the game executable (port\out\build\*), logs\bench_results.csv,
port\logs (it keeps the decoded game image) or the shader dump folders in logs\ (native_shaders,
rt_corpus*, rt_shaders*, runtime_shaders): all of these are INPUT of tools\shaders\build_corpus.ps1.

Usage:
  powershell -File tools\clean.ps1                  # dry run, all groups
  powershell -File tools\clean.ps1 -Logs -Apply     # deletes only logs and screenshots
#>
param(
  [switch]$Apply,
  [switch]$Logs,
  [switch]$Caches,
  [switch]$TestBuilds
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (-not ($Logs -or $Caches -or $TestBuilds)) { $Logs = $Caches = $TestBuilds = $true }

# Paths this tool never deletes (nor anything that contains them).
$protected = @('.tools', 'game', 'artifacts', 'build\vulkan-m2', 'build\vulkan-m3-runtime', 'port\logs',
               'logs\native_shaders', 'logs\rt_corpus', 'logs\rt_corpus3', 'logs\rt_shaders', 'logs\rt_shaders2',
               'logs\runtime_shaders') |
  ForEach-Object { [IO.Path]::GetFullPath((Join-Path $root $_)).TrimEnd('\') }
$keepFile = [IO.Path]::GetFullPath((Join-Path $root 'logs\bench_results.csv'))

function Test-Protected([string]$path) {
  $full = [IO.Path]::GetFullPath($path).TrimEnd('\')
  if (-not $full.StartsWith("$root\", [StringComparison]::OrdinalIgnoreCase)) { return $true }
  if ($full -eq $keepFile) { return $true }
  foreach ($p in $protected) {
    if ($full -eq $p -or $full.StartsWith("$p\", [StringComparison]::OrdinalIgnoreCase) -or
        $p.StartsWith("$full\", [StringComparison]::OrdinalIgnoreCase)) { return $true }
  }
  return $false
}

function Get-PathSize([string]$path) {
  $item = Get-Item -LiteralPath $path -Force
  if (-not $item.PSIsContainer) { return $item.Length }
  $sum = (Get-ChildItem -LiteralPath $path -Recurse -File -Force -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum
  if ($sum) { return $sum } else { return 0 }
}

$targets = New-Object System.Collections.Generic.List[object]
function Add-Target([string]$group, [string]$path) {
  if (-not (Test-Path -LiteralPath $path)) { return }
  $full = (Resolve-Path -LiteralPath $path).Path
  if (Test-Protected $full) { return }
  $targets.Add([pscustomobject]@{ Group = $group; Path = $full })
}

if ($Logs) {
  # Only what is clearly disposable; any other folder in logs\ stays as it is.
  if (Test-Path "$root\logs") {
    Get-ChildItem "$root\logs" -File -Force |
      Where-Object { $_.Extension -in '.log', '.png' -or $_.Name -like 'bench_*' } |
      ForEach-Object { Add-Target 'logs' $_.FullName }
    Get-ChildItem "$root\logs" -Directory -Force -Filter 'vk_dump*' | ForEach-Object { Add-Target 'logs' $_.FullName }
  }
  Add-Target 'logs' "$root\first_run.log"
  Get-ChildItem "$root\port\out\build" -Directory -ErrorAction SilentlyContinue | ForEach-Object {
    if (Test-Path "$($_.FullName)\logs") {
      Get-ChildItem "$($_.FullName)\logs" -File -Filter '*.log' -Force | ForEach-Object { Add-Target 'logs' $_.FullName }
    }
  }
}
if ($Caches) {
  foreach ($base in 'tools', 'tests') {
    Get-ChildItem "$root\$base" -Recurse -Directory -Force -Filter '__pycache__' -ErrorAction SilentlyContinue |
      ForEach-Object { Add-Target 'caches' $_.FullName }
  }
  foreach ($rel in '.pytest_cache', 'launcher\bin', 'launcher\obj', 'tests\launcher\bin', 'tests\launcher\obj') {
    Add-Target 'caches' "$root\$rel"
  }
}
if ($TestBuilds) {
  foreach ($rel in 'build\tests-native', 'build\tests-vulkan', 'build\vulkan-game', 'build\vulkan-main') {
    Add-Target 'testbuilds' "$root\$rel"
  }
}

if ($Apply -and (Get-Process superman_returns -ErrorAction SilentlyContinue)) {
  throw 'The game is running (superman_returns.exe): close it before deleting.'
}

foreach ($t in $targets) { $t | Add-Member -NotePropertyName Bytes -NotePropertyValue (Get-PathSize $t.Path) }
$mb = { param($b) '{0,9:N1} MB' -f ($b / 1MB) }

if (-not $targets.Count) { Write-Output 'Nothing to clean.'; return }
$total = 0
foreach ($g in $targets | Group-Object Group) {
  $bytes = ($g.Group | Measure-Object Bytes -Sum).Sum
  $total += $bytes
  Write-Output ("[{0}] {1} items, {2}" -f $g.Name, $g.Count, (& $mb $bytes).Trim())
  # Few items: list each one. Many (logs and screenshots): only the 8 largest.
  $list = if ($g.Count -le 12) { $g.Group } else { $g.Group | Sort-Object Bytes -Descending | Select-Object -First 8 }
  foreach ($t in $list) { Write-Output ("  {0}  {1}" -f (& $mb $t.Bytes), $t.Path.Substring($root.Length + 1)) }
  if ($g.Count -gt 12) { Write-Output ("  ... and {0} more smaller items" -f ($g.Count - 8)) }
}
Write-Output ("Total: {0}" -f (& $mb $total).Trim())

if (-not $Apply) {
  Write-Output 'Dry run: nothing was deleted. Run with -Apply to delete.'
  return
}
foreach ($t in $targets) {
  if (Test-Protected $t.Path) { throw "Refused (protected): $($t.Path)" }
  Remove-Item -LiteralPath $t.Path -Recurse -Force
}
Write-Output ("Deleted: {0}" -f (& $mb $total).Trim())
