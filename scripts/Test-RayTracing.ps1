param([string]$Python='python', [switch]$Downtown, [string]$Viewer='')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$viewer=if($Viewer){$Viewer}else{Join-Path $repo 'out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe'}
$captures=Join-Path $repo 'out\captures\ray-tracing'
New-Item -ItemType Directory -Force -Path $captures | Out-Null
$mirror=Join-Path $repo 'out\tests\rt-mirror'
& $Python (Join-Path $repo 'tests\make_rt_fixture.py') $mirror
if($LASTEXITCODE){throw 'Mirror fixture generation failed'}
$matte=Join-Path $repo 'out\tests\rt-matte'
& $Python (Join-Path $repo 'tests\make_rt_fixture.py') $matte --matte
if($LASTEXITCODE){throw 'Matte fixture generation failed'}
$rough=Join-Path $repo 'out\tests\rt-rough'
& $Python (Join-Path $repo 'tests\make_rt_fixture.py') $rough --matte --rough
if($LASTEXITCODE){throw 'Rough fixture generation failed'}
$single=Join-Path $repo 'out\tests\rt-single-sided'
& $Python (Join-Path $repo 'tests\make_rt_fixture.py') $single --single-sided
if($LASTEXITCODE){throw 'Single-sided fixture generation failed'}
$transparent=Join-Path $repo 'out\tests\rt-transparent'
& $Python (Join-Path $repo 'tests\make_rt_fixture.py') $transparent --blend
if($LASTEXITCODE){throw 'Transparent fixture generation failed'}
$leaves=@{}
foreach($kind in @('mask','clear','solid','tint')) {
    $leaves[$kind]=Join-Path $repo "out\tests\rt-leaves-$kind"
    $arguments=@((Join-Path $repo 'tests\make_fog_fixture.py'),$leaves[$kind],'--leaf-canopy')
    if($kind -eq 'clear'){$arguments+='--canopy-clear'}
    if($kind -eq 'solid'){$arguments+='--canopy-solid'}
    if($kind -eq 'tint'){$arguments+='--alternate-tint'}
    & $Python @arguments
    if($LASTEXITCODE){throw 'Alpha fixture generation failed'}
}
$defaults=@{
    ART_FORCE_RT_FEATURES='0';ART_MATERIAL_OVERRIDES=$null;ART_MATERIAL_ROOT=$null
    ART_FORCE_SHADOW_ATLAS='0';ART_CASCADE_DEMAND_TEST='0';ART_SHADOW_RECEIVER_CULL='1'
    ART_SCENE_PATH=$mirror; ART_SCENE_SETTINGS='0'; ART_VIEWER_CAMERA='0,0.04,0.4,0,-12'
    ART_VIEWER_WIDTH='640'; ART_VIEWER_HEIGHT='360'; ART_VIEWER_DURATION_MS='1000'
    ART_VIEWER_HIDE_UI='1'; ART_VIEWER_LOCK_CAMERA='0'; ART_VIEWER_LOCK_VIEWPORT='1'
    ART_VIEWER_SPIN_TEST='0'; ART_VIEWER_RESIZE_TEST='0'; ART_VIEWER_SHADOW_TEST='0'; ART_CASCADE_SELF_TEST='0'
    ART_GPU_DEBUG='1'; ART_GRAPH_EXECUTOR='1'; ART_VSYNC='0'; ART_DEPTH_PREPASS='1'
    ART_AO='off'; ART_AO_DEBUG='0'; ART_AO_SELF_TEST='0'; ART_SKY='0'; ART_FOG='0'
    ART_SHADOWS='1'; ART_SUN_AZIMUTH='35'; ART_SUN_ELEVATION='55'; ART_SUN_INTENSITY='3'
    ART_RT_SHADOWS='1'; ART_RT_REFLECTIONS='1'; ART_RT_VOLUME_SHADOWS='0'
    ART_RT_REFLECTION_SAMPLES='4'; ART_RT_VOLUME_STRIDE='1'; ART_RT_MEMORY_MB='2048'
    ART_RT_FORCE_UNAVAILABLE='0'; ART_RT_DISTANCE='2'; ART_RT_BIAS='.00001'; ART_RT_REFLECTION_GAIN='1'
    ART_FOG_COUNT='1'; ART_FOG_SIZE='.65'; ART_FOG_DISTANCE='.35'; ART_FOG_DENSITY='2'
    ART_FOG_COLOR='.9,.85,.7'; ART_FOG_AMBIENT='.015'; ART_FOG_SUN_GAIN='6'; ART_FOG_ANISOTROPY='.1'
    ART_FOG_STEPS='64'; ART_FOG_SUN_SHADOWS='1'; ART_FOG_SHADOW_SOFTNESS='0'; ART_FOG_DEBUG='0'
    ART_VIEWER_CAPTURE=$null
}
$saved=@{}
foreach($key in $defaults.Keys){$saved[$key]=[Environment]::GetEnvironmentVariable($key,'Process')}
function Run-Fixture([string]$Name,[hashtable]$Overrides,[bool]$RequireHardware=$true) {
    foreach($key in $defaults.Keys){[Environment]::SetEnvironmentVariable($key,$defaults[$key],'Process')}
    foreach($key in $Overrides.Keys){[Environment]::SetEnvironmentVariable($key,$Overrides[$key],'Process')}
    $env:ART_VIEWER_CAPTURE=Join-Path $captures "$Name.ppm"
    $log=Join-Path $captures "$Name.log"
    & $viewer *> $log
    if($LASTEXITCODE){throw "Ray fixture $Name exited $LASTEXITCODE; inspect $log"}
    if(Select-String -Path $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION|Live ID3D12' -Quiet){throw "GPU validation failed: $log"}
    if($RequireHardware -and !(Select-String -Path $log -Pattern 'Ray tracing: Hardware rays active' -Quiet)){throw "Hardware path not active: $log"}
    if(!(Test-Path -LiteralPath $env:ART_VIEWER_CAPTURE)){throw "Missing capture: $Name"}
    Write-Output "Ray fixture $Name passed"
}
try {
    Run-Fixture 'mirror-on' @{}
    Run-Fixture 'demand-toggle' @{ART_CASCADE_DEMAND_TEST='1'}
    Run-Fixture 'forced-atlas' @{ART_FORCE_SHADOW_ATLAS='1'}
    Run-Fixture 'transparent-atlas' @{ART_SCENE_PATH=$transparent}
    Run-Fixture 'transparent-reference' @{ART_SCENE_PATH=$transparent;ART_SHADOW_RECEIVER_CULL='0'}
    Run-Fixture 'fog-atlas' @{ART_FOG='1';ART_RT_VOLUME_SHADOWS='0'}
    Run-Fixture 'mirror-off' @{ART_RT_REFLECTIONS='0'}
    Run-Fixture 'rough-reflections-on' @{ART_SCENE_PATH=$rough;ART_RT_SHADOWS='0'}
    Run-Fixture 'rough-reflections-off' @{ART_SCENE_PATH=$rough;ART_RT_SHADOWS='0';ART_RT_REFLECTIONS='0'} $false
    Run-Fixture 'reflection-zero-gain' @{ART_RT_REFLECTION_GAIN='0'}
    Run-Fixture 'sun-on' @{ART_SCENE_PATH=$matte;ART_RT_REFLECTIONS='0'}
    Run-Fixture 'sun-off' @{ART_SCENE_PATH=$matte;ART_RT_REFLECTIONS='0';ART_SHADOWS='0'}
    Run-Fixture 'raster' @{ART_RT_SHADOWS='0';ART_RT_REFLECTIONS='0'} $false
    Run-Fixture 'single-sided' @{ART_SCENE_PATH=$single;ART_RT_SHADOWS='0';ART_RT_REFLECTIONS='0'} $false
    Run-Fixture 'unavailable' @{ART_RT_FORCE_UNAVAILABLE='1'} $false
    Run-Fixture 'resize' @{ART_VIEWER_RESIZE_TEST='1'}
    Run-Fixture 'edit' @{ART_CASCADE_SELF_TEST='1'}
    foreach($kind in @('mask','clear','solid','tint')) {
        Run-Fixture "fog-$kind" @{ART_SCENE_PATH=$leaves[$kind];ART_VIEWER_CAMERA='0,0,0.4,0,0';ART_FOG='1';ART_FOG_DEBUG='1';ART_RT_VOLUME_SHADOWS='1';ART_RT_SHADOWS='0';ART_RT_REFLECTIONS='0'}
    }
    Run-Fixture 'fog-stride2' @{ART_SCENE_PATH=$leaves['mask'];ART_VIEWER_CAMERA='0,0,0.4,0,0';ART_FOG='1';ART_FOG_DEBUG='1';ART_RT_VOLUME_SHADOWS='1';ART_RT_SHADOWS='0';ART_RT_REFLECTIONS='0';ART_RT_VOLUME_STRIDE='2'}
    foreach($kind in @('mask','tint')) {
        Run-Fixture "fog-soft-$kind" @{ART_SCENE_PATH=$leaves[$kind];ART_VIEWER_CAMERA='0,0,0.4,0,0';ART_FOG='1';ART_FOG_DEBUG='1';ART_RT_VOLUME_SHADOWS='1';ART_RT_SHADOWS='0';ART_RT_REFLECTIONS='0';ART_FOG_SHADOW_SOFTNESS='12'}
    }
    & $Python (Join-Path $repo 'tests\ray_capture_check.py') $captures
    if($LASTEXITCODE){throw 'Ray image checks failed'}
    if($Downtown) {
        Run-Fixture 'downtown-spin' @{
            ART_SCENE_PATH='D:\git\thirdlife\gltf\downtownwest_complete\parts'
            ART_VIEWER_CAMERA='-0.06974,-0.00514,-0.12833,0,-5';ART_VIEWER_DURATION_MS='20000'
            ART_VIEWER_WIDTH='1280';ART_VIEWER_HEIGHT='720';ART_VIEWER_SPIN_TEST='1'
            ART_SKY='1';ART_FOG='1';ART_FOG_SIZE='.01';ART_FOG_DISTANCE='.01';ART_FOG_DENSITY='150'
            ART_RT_VOLUME_SHADOWS='1';ART_RT_VOLUME_STRIDE='2'
        }
        $text=Get-Content (Join-Path $captures 'downtown-spin.log') -Raw
        if($text -notmatch 'Final camera: [^\r\n,]+,[^\r\n,]+,[^\r\n,]+,([\d.eE+-]+),'){throw 'Missing final camera yaw'}
        if([double]$Matches[1] -lt 6.283185){throw 'Camera failed to complete a full turn'}
    }
}
finally {
    foreach($key in $saved.Keys){[Environment]::SetEnvironmentVariable($key,$saved[$key],'Process')}
}
