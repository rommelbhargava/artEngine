param([string]$Python='python')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$viewer=Join-Path $repo 'out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe'
$room=Join-Path $repo 'out\tests\fog-room'
$proxy=Join-Path $repo 'out\tests\sky-proxy'
$captures=Join-Path $repo 'out\captures\sky-validation'
New-Item -ItemType Directory -Force -Path $captures | Out-Null
& $Python (Join-Path $repo 'tests\make_fog_fixture.py') $room
if($LASTEXITCODE){throw 'Sky fixture generation failed'}
& $Python (Join-Path $repo 'tests\make_fog_fixture.py') $proxy --sky-proxy
if($LASTEXITCODE){throw 'Sky proxy generation failed'}
$defaults=@{
    ART_RT_SHADOWS='0';ART_RT_REFLECTIONS='0';ART_RT_VOLUME_SHADOWS='0'
    ART_SCENE_PATH=$room; ART_VIEWER_CAMERA='0,0.7,0.4,0,40'
    ART_VIEWER_WIDTH='640'; ART_VIEWER_HEIGHT='360'; ART_VIEWER_DURATION_MS='1500'
    ART_VIEWER_HIDE_UI='1'; ART_AO='off'; ART_AO_DEBUG='0'; ART_AO_SELF_TEST='0'
    ART_DEPTH_PREPASS='1'; ART_GPU_DEBUG='1'; ART_GRAPH_EXECUTOR='1'; ART_SHADOWS='1'
    ART_VIEWER_SPIN_TEST='0'; ART_VIEWER_RESIZE_TEST='0'; ART_VIEWER_SHADOW_TEST='0'
    ART_CASCADE_SELF_TEST='0'; ART_VIEWER_LOCK_CAMERA='0'; ART_VIEWER_LOCK_VIEWPORT='0'
    ART_VIEWER_CAPTURE=$null; ART_FOG='0'; ART_FOG_COUNT='1'; ART_FOG_SIZE='.65'
    ART_FOG_DISTANCE='.35'; ART_FOG_DENSITY='2'; ART_FOG_COLOR='.9,.85,.7'
    ART_FOG_AMBIENT='.015'; ART_FOG_SUN_GAIN='6'; ART_FOG_ANISOTROPY='.1'
    ART_FOG_STEPS='64'; ART_FOG_SUN_SHADOWS='1'; ART_SUN_AZIMUTH='35'
    ART_FOG_DEBUG='0'; ART_FOG_SHADOW_SOFTNESS='4'
    ART_SUN_ELEVATION='55'; ART_SUN_INTENSITY='3'; ART_VSYNC='0'
    ART_SKY='1'; ART_SKY_REPLACE_IMPORTED='1'; ART_CLOUDS='1'; ART_SKY_TIME='0'; ART_SKY_EXPOSURE='1'
    ART_SCENE_SETTINGS='0'
    ART_SKY_RAYLEIGH='1'; ART_SKY_MIE='1'; ART_CLOUD_SHADOWS='1'
    ART_CLOUD_COVERAGE='.45'; ART_CLOUD_DENSITY='3'; ART_CLOUD_BASE='2000'
    ART_CLOUD_THICKNESS='1000'; ART_CLOUD_SCALE='.8'; ART_CLOUD_STEPS='32'
    ART_CLOUD_WIND_SPEED='15'; ART_CLOUD_WIND_ANGLE='0'; ART_SKY_ALTITUDE='100'; ART_SKY_METERS_PER_UNIT='1000'
}
$saved=@{}
foreach($key in $defaults.Keys){$saved[$key]=[Environment]::GetEnvironmentVariable($key,'Process')}
function Run-Fixture([string]$Name,[hashtable]$Overrides) {
    foreach($key in $defaults.Keys){[Environment]::SetEnvironmentVariable($key,$defaults[$key],'Process')}
    foreach($key in $Overrides.Keys){[Environment]::SetEnvironmentVariable($key,$Overrides[$key],'Process')}
    $env:ART_VIEWER_CAPTURE=Join-Path $captures "sky-$Name.ppm"
    $log=Join-Path $captures "sky-$Name.log"
    & $viewer *> $log
    if($LASTEXITCODE){throw "Sky fixture $Name failed; inspect $log"}
    if(Select-String -Path $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION|validation failed' -Quiet){throw "Graphics validation failed: $log"}
    Write-Output "Sky fixture $Name passed"
}
try {
    Run-Fixture 'off' @{ART_SKY='0'}
    Run-Fixture 'clear' @{ART_CLOUDS='0'}
    Run-Fixture 'clouds' @{}
    Run-Fixture 'repeat' @{}
    Run-Fixture 'coverage-zero' @{ART_CLOUD_COVERAGE='0'}
    Run-Fixture 'density-zero' @{ART_CLOUD_DENSITY='0'}
    Run-Fixture 'no-self-shadow' @{ART_CLOUD_SHADOWS='0'}
    Run-Fixture 'wind' @{ART_SKY_TIME='60'}
    Run-Fixture 'translated' @{ART_VIEWER_CAMERA='-0.9,0.7,0.4,0,40'}
    Run-Fixture 'sun' @{ART_CLOUDS='0'; ART_SUN_AZIMUTH='110'}
    Run-Fixture 'zero-scattering' @{ART_CLOUDS='0'; ART_SKY_RAYLEIGH='0'; ART_SKY_MIE='0'}
    Run-Fixture 'geometry-off' @{ART_SKY='0'; ART_VIEWER_CAMERA='0,0,0.4,0,0'}
    Run-Fixture 'geometry-on' @{ART_VIEWER_CAMERA='0,0,0.4,0,0'}
    Run-Fixture 'fog' @{ART_FOG='1'; ART_VIEWER_CAMERA='0,0,0.4,0,0'}
    Run-Fixture 'proxy-hidden' @{ART_SCENE_PATH=$proxy; ART_VIEWER_CAMERA='0,0,0.4,0,0'}
    Run-Fixture 'proxy-kept' @{ART_SCENE_PATH=$proxy; ART_SKY_REPLACE_IMPORTED='0'; ART_VIEWER_CAMERA='0,0,0.4,0,0'}
    Run-Fixture 'proxy-off' @{ART_SCENE_PATH=$proxy; ART_SKY='0'; ART_VIEWER_CAMERA='0,0,0.4,0,0'}
    Run-Fixture 'inside-cloud' @{ART_VIEWER_CAMERA='0,2.4,0.4,0,0'}
    Run-Fixture 'high-quality' @{ART_CLOUD_STEPS='96'}
    Run-Fixture 'resize' @{ART_VIEWER_RESIZE_TEST='1'; ART_FOG='1'}
    Run-Fixture 'spin' @{ART_VIEWER_SPIN_TEST='1'; ART_VIEWER_DURATION_MS='9000'}
    & $Python (Join-Path $repo 'tests\sky_capture_check.py') $captures
    if($LASTEXITCODE){throw 'Sky image invariants failed'}
    Write-Output "Sky validation passed. Captures: $captures"
}
finally {
    foreach($key in $saved.Keys){[Environment]::SetEnvironmentVariable($key,$saved[$key],'Process')}
}
