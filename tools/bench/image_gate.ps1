<#
Bench image gate: compares the screenshot taken when the HUD is detected
(logs\bench_<Name>_start.png, saved by bench.ps1) with a reference from a good build
(artifacts\golden\start.png, local and ignored by Git).

Two layers (see image_gate_lib.ps1): global PSNR and histogram, loose (they only catch gross failures), and fixed
regions (logo and HUD bars, the character's cape) by mean colour difference, chromaticity and PSNR. The camera
angle at the start of the level varies between runs; the HUD and the character stay in the same place.

  -Mode record   writes the reference from the screenshot (run it on a build known to be good)
  -Mode check    compares; exits with an error if it fails

Usage: tools\bench\image_gate.ps1 -Name <bench name> -Mode record|check
Usually called by: tools\bench\bench_api.ps1 -Gate record|check
#>
param(
  [Parameter(Mandatory)] [string]$Name,
  [Parameter(Mandatory)] [ValidateSet('record', 'check')] [string]$Mode
)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
. "$PSScriptRoot\image_gate_lib.ps1"
$shot = "$root\logs\bench_${Name}_start.png"
$golden = "$root\artifacts\golden\start.png"
if (-not (Test-Path -LiteralPath $shot)) { throw "Screenshot not found: $shot (the bench must reach gameplay first)" }

if ($Mode -eq 'record') {
  New-Item -ItemType Directory -Force (Split-Path $golden) | Out-Null
  Copy-Item -LiteralPath $shot -Destination $golden -Force
  Write-Output "GATE recorded $golden"
  return
}

if (-not (Test-Path -LiteralPath $golden)) { throw "No reference at ${golden}: run once with -Gate record on a build known to be good" }
$result = Compare-GateImages -Reference $golden -Candidate $shot
$invariant = [cultureinfo]::InvariantCulture
$verdict = if ($result.Pass) { 'PASS' } else { 'FAIL' }
Write-Output ("GATE {0} {1} psnr={2} dB hist={3} {4} {5}" -f $verdict, $Name, $result.Psnr.ToString('0.0', $invariant), $result.Histogram.ToString('0.000', $invariant), (Format-GateRegions $result), $result.Reason)
Add-GateCsvRow "$root\logs\bench_gate.csv" $Name $verdict $result
if (-not $result.Pass) { throw "Image gate failed for ${Name}: $($result.Reason)" }
