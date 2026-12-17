<#
Runs tools\bench\bench.ps1 with the arguments the launcher passes for the chosen API (1280x720 window,
30 FPS limit by default, enhancement options at the game's defaults). The result goes to logs\bench_results.csv.

Usage: tools\bench\bench_api.ps1 -Api vulkan|d3d12 -Name <label> [-FpsLimit 60] [-Profile] [-Timeline] [-TimelineDetail] [-Gate record|check] [-Exe <path>]
  -Profile sets SR_VULKAN_PROFILE=1 and copies the game log to logs\bench_<Name>.log.
  -Timeline sets SR_FRAME_TIMELINE, writes logs\timeline_<Name>.csv and prints the limiting-stage table
            (tools\analysis\frame_timeline_report.py), also saved to logs\timeline_<Name>.txt.
  -TimelineDetail only works together with -Timeline: sets SR_FRAME_TIMELINE_DETAIL=1, which adds the fine
            counters of the game thread's front end (frontend, fe_*, game_guest, frontend_other). It costs two
            clock reads (start and end) per timed region (see docs\upstream-notes\native-renderer-timeline.md).
  -Gate    record writes the image reference (a good build); check compares and fails if the image differs (tools\bench\image_gate.ps1).
  -Exe     default: port\out\build\win-amd64-dist\superman_returns.exe
#>
param(
  [Parameter(Mandatory)] [ValidateSet('vulkan', 'd3d12')] [string]$Api,
  [Parameter(Mandatory)] [string]$Name,
  [string]$Exe = '',
  [ValidateRange(0, 1000)] [int]$FpsLimit = 30,
  [string]$ExtraGameArgs = '',
  [switch]$Profile,
  [switch]$Timeline,
  [switch]$TimelineDetail,
  [string]$WindowMetadata = '',
  [switch]$FrameGeneration,
  [string]$FrameGenerationDll = 'C:\Program Files (x86)\Steam\steamapps\common\Lossless Scaling\Lossless.dll',
  [ValidateSet('', 'record', 'check')] [string]$Gate = ''
)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $Exe) { $Exe = "$root\port\out\build\win-amd64-dist\superman_returns.exe" }
$gameArgs = @(
  '--sr_renderer=native', '--sr_preset=custom', "--sr_native_api=$Api", '--sr_render_scale=100',
  '--window_width=1280', '--window_height=720', '--vsync=true', '--d3d12_adapter=-1',
  "--sr_native_fps_limit=$FpsLimit", '--sr_native_render_scale=1', '--sr_native_anisotropic_filtering=-1',
  '--sr_native_fxaa=false', '--sr_native_shadow_quality=1', '--sr_native_msaa_samples=1',
  '--mnk_mode=true', '--mnk_mouse=true'
) -join ' '
if ($ExtraGameArgs.Trim()) { $gameArgs += ' ' + $ExtraGameArgs.Trim() }
if($FrameGeneration) {
  if(-not (Test-Path -LiteralPath $FrameGenerationDll -PathType Leaf)) {throw "Lossless.dll missing: $FrameGenerationDll"}
  $gameArgs += ' --sr_lsfg=true --sr_lsfg_mode=performance --sr_lsfg_dll="' + $FrameGenerationDll + '"'
} else { $gameArgs += ' --sr_lsfg=false' }
$prevProfile = $env:SR_VULKAN_PROFILE
$prevTimeline = $env:SR_FRAME_TIMELINE
$prevTimelineDetail = $env:SR_FRAME_TIMELINE_DETAIL
$timelineCsv = "$root\logs\timeline_$Name.csv"
try {
  if ($Profile) { $env:SR_VULKAN_PROFILE = '1' }
  if ($Timeline) {
    Remove-Item $timelineCsv -ErrorAction SilentlyContinue
    Remove-Item "$root\logs\timeline_$Name.txt" -ErrorAction SilentlyContinue
    $env:SR_FRAME_TIMELINE = $timelineCsv
    if ($TimelineDetail) { $env:SR_FRAME_TIMELINE_DETAIL = '1' }
  }
  & "$PSScriptRoot\bench.ps1" -Name $Name -Exe $Exe -ExtraArgs $gameArgs -TitleTimeout 180 -WorldTimeout 200 -WindowMetadata $WindowMetadata
  if ($Gate) { & "$PSScriptRoot\image_gate.ps1" -Name $Name -Mode $Gate }
} finally {
  # The game has finished: restore the environment variables first, so that no failure below
  # leaks SR_FRAME_TIMELINE / SR_FRAME_TIMELINE_DETAIL / SR_VULKAN_PROFILE into the caller's session or hides the bench error.
  if ($null -ne $prevTimeline) { $env:SR_FRAME_TIMELINE = $prevTimeline } else { Remove-Item env:SR_FRAME_TIMELINE -ErrorAction SilentlyContinue }
  if ($null -ne $prevTimelineDetail) { $env:SR_FRAME_TIMELINE_DETAIL = $prevTimelineDetail } else { Remove-Item env:SR_FRAME_TIMELINE_DETAIL -ErrorAction SilentlyContinue }
  if ($null -ne $prevProfile) { $env:SR_VULKAN_PROFILE = $prevProfile } else { Remove-Item env:SR_VULKAN_PROFILE -ErrorAction SilentlyContinue }
  # Keep diagnostic evidence even when gameplay validation rejects the run.
  # The next invocation clears game.log before launching the game.
  if (Test-Path "$root\logs\game.log") {
    Copy-Item "$root\logs\game.log" "$root\logs\bench_$Name.log" -Force
  }
  if ($Timeline -and -not (Test-Path $timelineCsv)) {
    Write-Warning "timeline csv missing: $timelineCsv"
  }
  if ($Timeline -and (Test-Path $timelineCsv)) {
    # Best-effort: a failure in the report must not hide the bench result or abort this finally block.
    try {
      # The report may hold non-ASCII text: force UTF-8 for Python's output and for PowerShell's reading (5.1 would use the OEM code page).
      $prevConsoleEnc = [Console]::OutputEncoding
      $prevPyEnc = $env:PYTHONIOENCODING
      try {
        [Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)
        $env:PYTHONIOENCODING = 'utf-8'
        $budgetMs = if ($FpsLimit -gt 0) { 1000.0 / $FpsLimit } else { 1000.0 / 60.0 }
        $report = @(python "$root\tools\analysis\frame_timeline_report.py" $timelineCsv --budget-ms ($budgetMs.ToString('0.000000', [System.Globalization.CultureInfo]::InvariantCulture)))
        if ($LASTEXITCODE -ne 0) { throw "frame_timeline_report.py exited with code $LASTEXITCODE" }
      } finally {
        try { [Console]::OutputEncoding = $prevConsoleEnc } catch { }
        if ($null -ne $prevPyEnc) { $env:PYTHONIOENCODING = $prevPyEnc } else { Remove-Item env:PYTHONIOENCODING -ErrorAction SilentlyContinue }
      }
      $report | Set-Content "$root\logs\timeline_$Name.txt" -Encoding UTF8
      $report
    } catch {
      Write-Warning "Timeline report not written: $($_.Exception.Message)"
    }
  }
}
