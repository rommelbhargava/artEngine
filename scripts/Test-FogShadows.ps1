param([string]$Python='python')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$viewer=Join-Path $repo 'out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe'
$green=Join-Path $repo 'out\tests\fog-leaves-green'
$purple=Join-Path $repo 'out\tests\fog-leaves-purple'
$captures=Join-Path $repo 'out\captures\fog-leaves'
New-Item -ItemType Directory -Force -Path $captures | Out-Null
& $Python (Join-Path $repo 'tests\make_fog_fixture.py') $green --leaf-canopy
if($LASTEXITCODE){throw 'Leaf fixture generation failed'}
& $Python (Join-Path $repo 'tests\make_fog_fixture.py') $purple --leaf-canopy --alternate-tint
if($LASTEXITCODE){throw 'Leaf tint fixture generation failed'}
$defaults=@{
    ART_RT_SHADOWS='0';ART_RT_REFLECTIONS='0';ART_RT_VOLUME_SHADOWS='0'
    ART_SCENE_PATH=$green; ART_SCENE_SETTINGS='0'; ART_VIEWER_CAMERA='0,0,0.4,0,0'
    ART_VIEWER_WIDTH='640'; ART_VIEWER_HEIGHT='360'; ART_VIEWER_DURATION_MS='1000'
    ART_VIEWER_HIDE_UI='1'; ART_AO='off'; ART_AO_DEBUG='0'; ART_AO_SELF_TEST='0'
    ART_DEPTH_PREPASS='1'; ART_GPU_DEBUG='1'; ART_GRAPH_EXECUTOR='1'; ART_SHADOWS='1'
    ART_VIEWER_SPIN_TEST='0'; ART_VIEWER_RESIZE_TEST='0'; ART_VIEWER_SHADOW_TEST='0'
    ART_CASCADE_SELF_TEST='0'; ART_VIEWER_LOCK_CAMERA='0'; ART_VIEWER_LOCK_VIEWPORT='0'
    ART_VIEWER_CAPTURE=$null; ART_FOG='1'; ART_FOG_COUNT='1'; ART_FOG_SIZE='.65'
    ART_FOG_DISTANCE='.35'; ART_FOG_DENSITY='2'; ART_FOG_COLOR='.9,.85,.7'
    ART_FOG_AMBIENT='.015'; ART_FOG_SUN_GAIN='6'; ART_FOG_ANISOTROPY='.1'
    ART_FOG_STEPS='96'; ART_FOG_SUN_SHADOWS='1'; ART_FOG_SHADOW_SOFTNESS='0'; ART_FOG_DEBUG='1'
    ART_SKY='0'; ART_SUN_AZIMUTH='35'; ART_SUN_ELEVATION='55'; ART_SUN_INTENSITY='3'; ART_VSYNC='0'
}
$saved=@{}
foreach($key in $defaults.Keys){$saved[$key]=[Environment]::GetEnvironmentVariable($key,'Process')}
function Run-Fixture([string]$Name,[hashtable]$Overrides) {
    foreach($key in $defaults.Keys){[Environment]::SetEnvironmentVariable($key,$defaults[$key],'Process')}
    foreach($key in $Overrides.Keys){[Environment]::SetEnvironmentVariable($key,$Overrides[$key],'Process')}
    $env:ART_VIEWER_CAPTURE=Join-Path $captures "$Name.ppm"
    $log=Join-Path $captures "$Name.log"
    & $viewer *> $log
    if($LASTEXITCODE){throw "Fog shadow fixture $Name failed; inspect $log"}
    if(Select-String -Path $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION' -Quiet){throw "Graphics validation failed: $log"}
    Write-Output "Fog shadow fixture $Name passed"
}
try {
    Run-Fixture 'leaf-sharp' @{}
    Run-Fixture 'leaf-default' @{ART_FOG_SHADOW_SOFTNESS='4'}
    Run-Fixture 'leaf-soft' @{ART_FOG_SHADOW_SOFTNESS='12'}
    Run-Fixture 'leaf-color' @{ART_SCENE_PATH=$purple}
    Run-Fixture 'leaf-trans-sharp' @{ART_FOG_DEBUG='2'}
    Run-Fixture 'leaf-trans-soft' @{ART_FOG_DEBUG='2';ART_FOG_SHADOW_SOFTNESS='12'}
    Run-Fixture 'surface-sharp' @{ART_FOG_DEBUG='0';ART_FOG='0'}
    Run-Fixture 'surface-soft' @{ART_FOG_DEBUG='0';ART_FOG='0';ART_FOG_SHADOW_SOFTNESS='12'}
    Run-Fixture 'leaf-unshadowed' @{ART_FOG_SUN_SHADOWS='0'}
    & $Python (Join-Path $repo 'tests\fog_shadow_capture_check.py') $captures
    if($LASTEXITCODE){throw 'Fog shadow image checks failed'}
}
finally {
    foreach($key in $saved.Keys){[Environment]::SetEnvironmentVariable($key,$saved[$key],'Process')}
}
