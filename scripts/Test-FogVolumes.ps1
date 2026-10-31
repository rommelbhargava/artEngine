param(
    [string]$SponzaPath='D:\git\engine\assets\sponza\glTF',
    [string]$Python='python'
)
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$viewer=Join-Path $repo 'out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe'
$captures=Join-Path $repo 'out\captures\fog-validation'
$room=Join-Path $repo 'out\tests\fog-room'
New-Item -ItemType Directory -Force -Path $captures | Out-Null
& $Python (Join-Path $repo 'tests\make_fog_fixture.py') $room
if($LASTEXITCODE){throw 'Fog fixture generation failed'}
$defaults=@{
    ART_RT_SHADOWS='0';ART_RT_REFLECTIONS='0';ART_RT_VOLUME_SHADOWS='0'
    ART_SCENE_PATH=$SponzaPath; ART_VIEWER_CAMERA='0,0.05,0,0,0'
    ART_VIEWER_WIDTH='640'; ART_VIEWER_HEIGHT='360'; ART_VIEWER_DURATION_MS='1000'
    ART_VIEWER_HIDE_UI='1'; ART_AO='off'; ART_AO_DEBUG='0'; ART_AO_SELF_TEST='0'
    ART_DEPTH_PREPASS='1'; ART_GPU_DEBUG='1'; ART_GRAPH_EXECUTOR='1'; ART_SHADOWS='1'
    ART_VIEWER_SPIN_TEST='0'; ART_VIEWER_RESIZE_TEST='0'; ART_VIEWER_SHADOW_TEST='0'
    ART_CASCADE_SELF_TEST='0'; ART_VIEWER_LOCK_CAMERA='0'; ART_VIEWER_LOCK_VIEWPORT='0'
    ART_VIEWER_CAPTURE=$null; ART_FOG='1'; ART_FOG_COUNT='1'; ART_FOG_SIZE='.02'
    ART_FOG_DISTANCE='.03'; ART_FOG_DENSITY='150'; ART_FOG_COLOR='.3,.7,.9'
    ART_FOG_AMBIENT='1'; ART_FOG_SUN_GAIN='0'; ART_FOG_ANISOTROPY='0'
    ART_FOG_STEPS='64'; ART_FOG_SUN_SHADOWS='1'; ART_SUN_AZIMUTH='35'
    ART_FOG_DEBUG='0'; ART_FOG_SHADOW_SOFTNESS='4'
    ART_SKY='0'
    ART_SCENE_SETTINGS='0'
    ART_SUN_ELEVATION='55'; ART_SUN_INTENSITY='3'; ART_VSYNC='0'
}
$saved=@{}
foreach($key in $defaults.Keys){$saved[$key]=[Environment]::GetEnvironmentVariable($key,'Process')}
function Run-Fixture([string]$Name,[hashtable]$Overrides) {
    foreach($key in $defaults.Keys){[Environment]::SetEnvironmentVariable($key,$defaults[$key],'Process')}
    foreach($key in $Overrides.Keys){[Environment]::SetEnvironmentVariable($key,$Overrides[$key],'Process')}
    $env:ART_VIEWER_CAPTURE=Join-Path $captures "fog-$Name.ppm"
    $log=Join-Path $captures "fog-$Name.log"
    & $viewer *> $log
    if($LASTEXITCODE){throw "Fog fixture $Name failed; inspect $log"}
    if(Select-String -Path $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION|validation failed' -Quiet){throw "Graphics validation failed: $log"}
    Write-Output "Fog fixture $Name passed"
}
try {
    Run-Fixture 'off' @{ART_FOG='0'}
    Run-Fixture 'on' @{}
    Run-Fixture 'zero' @{ART_FOG_DENSITY='0'}
    Run-Fixture 'behind' @{ART_FOG_DISTANCE='-.03'}
    Run-Fixture 'inside' @{ART_FOG_DISTANCE='0'}
    Run-Fixture 'occluded' @{ART_FOG_DISTANCE='1'}
    Run-Fixture 'triple' @{ART_FOG_COUNT='3'}
    Run-Fixture 'equivalent' @{ART_FOG_DENSITY='450'}
    Run-Fixture 'resize' @{ART_VIEWER_RESIZE_TEST='1'}
    Run-Fixture 'no-depth' @{ART_DEPTH_PREPASS='0'}
    $rays=@{
        ART_SCENE_PATH=$room; ART_VIEWER_CAMERA='0,0,0.4,0,0'; ART_FOG_SIZE='.65'
        ART_FOG_DISTANCE='.35'; ART_FOG_DENSITY='2'; ART_FOG_COLOR='.9,.85,.7'
        ART_FOG_AMBIENT='.015'; ART_FOG_SUN_GAIN='6'; ART_FOG_ANISOTROPY='.1'
    }
    Run-Fixture 'rays-clear' ($rays + @{ART_FOG='0'})
    Run-Fixture 'rays-shadowed' $rays
    $rays.ART_FOG_SUN_SHADOWS='0'
    Run-Fixture 'rays-unshadowed' $rays
    $rays.ART_FOG_SUN_SHADOWS='1'; $rays.ART_FOG_STEPS='128'
    Run-Fixture 'rays-reference' $rays
    $rays.ART_FOG_STEPS='16'
    Run-Fixture 'rays-low' $rays
    $rays.ART_FOG_STEPS='64'; $rays.ART_VIEWER_RESIZE_TEST='1'
    Run-Fixture 'rays-resize' $rays
    $rays.Remove('ART_VIEWER_RESIZE_TEST')
    $rays.ART_FOG_STEPS='64'; $rays.ART_FOG_SUN_GAIN='0'; $rays.ART_FOG_AMBIENT='0'
    Run-Fixture 'rays-absorbing' $rays
    & $Python (Join-Path $repo 'tests\fog_capture_check.py') $captures
    if($LASTEXITCODE){throw 'Fog image invariants failed'}
    Write-Output "Fog validation passed. Captures: $captures"
}
finally {
    foreach($key in $saved.Keys){[Environment]::SetEnvironmentVariable($key,$saved[$key],'Process')}
}
