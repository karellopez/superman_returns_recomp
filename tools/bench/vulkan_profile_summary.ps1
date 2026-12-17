# Summarises a Vulkan log written with SR_VULKAN_PROFILE=1: the last 3 averages over 120 frames of the
# Vulkan profile (recording) and the last 3 lines of the texture capture (game thread).
# Usage: tools\bench\vulkan_profile_summary.ps1 -Log logs\bench_<Name>.log
param([Parameter(Mandatory)] [string]$Log)
'--- Vulkan profile (ms/frame, average over 120 frames)'
Select-String -Path $Log -Pattern 'Vulkan profile \(ms/frame' | Select-Object -Last 3 |
  ForEach-Object { ($_.Line -replace '^.*over 120\): ', '') -replace ' \| draws=.*$', '' }
'--- native Vulkan capture (game thread)'
Select-String -Path $Log -Pattern 'native Vulkan capture frame' | Select-Object -Last 3 |
  ForEach-Object { $_.Line -replace '^.*native Vulkan capture ', '' }
