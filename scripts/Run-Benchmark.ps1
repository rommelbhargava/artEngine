param(
    [ValidateSet('Debug','Release')][string]$Configuration='Release',
    [int]$Warmup=2,
    [int]$Samples=5,
    [int]$DurationMs=250,
    [string]$ScenePath="$PSScriptRoot\..\tests\fixtures\gltf\triangle-punctual-lights.gltf",
    [string]$Output="$PSScriptRoot\..\out\benchmarks\viewer-baseline.json"
)
$ErrorActionPreference='Stop'
if($Warmup -lt 0 -or $Samples -lt 2){throw 'Warmup must be non-negative and Samples must be at least 2'}
$repoRoot=Split-Path $PSScriptRoot -Parent
$viewer=Join-Path $repoRoot "out\build\windows-gltf-qhwi\apps\viewer\$Configuration\art_viewer.exe"
if(-not(Test-Path -LiteralPath $viewer)){throw "Build art_viewer $Configuration first"}
if(-not(Test-Path -LiteralPath $ScenePath)){throw "Scene not found: $ScenePath"}
New-Item -ItemType Directory -Force -Path (Split-Path $Output -Parent) | Out-Null
$settings=@{ART_SCENE_PATH=$ScenePath;ART_AO='gtao';ART_AO_TEMPORAL='1';ART_VIEWER_HIDE_UI='1';ART_VIEWER_WIDTH='640';ART_VIEWER_HEIGHT='360';ART_VIEWER_DURATION_MS="$DurationMs";ART_VSYNC='0';ART_GRAPH_EXECUTOR='1';ART_GPU_DEBUG='0'}
function Invoke-Sample {
    $old=@{}
    try { foreach($key in $settings.Keys){$old[$key]=[Environment]::GetEnvironmentVariable($key,'Process');[Environment]::SetEnvironmentVariable($key,$settings[$key],'Process')}; $text=(& $viewer 2>&1 | Out-String) } finally { foreach($key in $old.Keys){[Environment]::SetEnvironmentVariable($key,$old[$key],'Process')} }
    if($LASTEXITCODE -ne 0){throw "Viewer benchmark exited $LASTEXITCODE`n$text"}
    $metrics=[regex]::Match($text,'Performance metrics: record=([0-9.]+)ms, fence=([0-9.]+)ms, present=([0-9.]+)ms, GPU=([0-9.]+)ms')
    $fps=[regex]::Match($text,'Frame throughput: .* = ([0-9.]+) FPS')
    $memory=[regex]::Match($text,'Shared lighting memory allocated: .*?, ([0-9]+) bytes')
    $device=[regex]::Match($text,'Selected D3D12 Device: .*?Device Name: ([^\.]+)\.')
    if(-not $metrics.Success -or -not $fps.Success -or -not $memory.Success){throw "Benchmark output missing timing evidence`n$text"}
    [pscustomobject]@{record_ms=[double]$metrics.Groups[1].Value;fence_ms=[double]$metrics.Groups[2].Value;present_ms=[double]$metrics.Groups[3].Value;gpu_ms=[double]$metrics.Groups[4].Value;fps=[double]$fps.Groups[1].Value;memory_bytes=[long]$memory.Groups[1].Value;hardware=if($device.Success){$device.Groups[1].Value.Trim()}else{'unknown'}}
}
for($i=0;$i -lt $Warmup;$i++){[void](Invoke-Sample)}
$rows=@();for($i=0;$i -lt $Samples;$i++){$rows+=Invoke-Sample}
function Percentile($values,[double]$p){$sorted=@($values|Sort-Object);$index=[Math]::Min($sorted.Count-1,[Math]::Max(0,[int][Math]::Ceiling($sorted.Count*$p)-1));return [Math]::Round([double]$sorted[$index],6)}
$revision=(& git -C $repoRoot rev-parse --short HEAD).Trim()
$result=[ordered]@{schema='artEngine.benchmark.v1';revision=$revision;backend='qhwi-d3d12';configuration=$Configuration;scene=[IO.Path]::GetFullPath($ScenePath);resolution='640x360';warmup=$Warmup;samples=$Samples;duration_ms=$DurationMs;tolerance='timings may vary with desktop load; compare p50/p95 on the same adapter';hardware=$rows[0].hardware;memory_bytes=($rows|Select-Object -First 1).memory_bytes;cpu_record_ms=[ordered]@{p50=Percentile ($rows|% record_ms) .5;p95=Percentile ($rows|% record_ms) .95};cpu_fence_ms=[ordered]@{p50=Percentile ($rows|% fence_ms) .5;p95=Percentile ($rows|% fence_ms) .95};cpu_present_ms=[ordered]@{p50=Percentile ($rows|% present_ms) .5;p95=Percentile ($rows|% present_ms) .95};gpu_ms=[ordered]@{p50=Percentile ($rows|% gpu_ms) .5;p95=Percentile ($rows|% gpu_ms) .95};fps=[ordered]@{p50=Percentile ($rows|% fps) .5;p95=Percentile ($rows|% fps) .95}}
$result|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $Output
Get-Content -LiteralPath $Output
