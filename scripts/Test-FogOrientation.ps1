param([string]$Python='python', [string]$Viewer='')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$viewer=if($Viewer){$Viewer}else{Join-Path $repo 'out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe'}
$captures=Join-Path $repo 'out\captures\fog-orientation'
New-Item -ItemType Directory -Force -Path $captures | Out-Null
$defaults=@{
    ART_FORCE_RT_FEATURES='0';ART_MATERIAL_OVERRIDES=$null;ART_MATERIAL_ROOT=$null
    ART_FORCE_SHADOW_ATLAS='0';ART_CASCADE_DEMAND_TEST='0';ART_SHADOW_RECEIVER_CULL='1'
    ART_SCENE_PATH=''; ART_SCENE_SETTINGS='0'; ART_VIEWER_CAMERA='0,0.04,0.4,0,-12'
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
    foreach($angle in @(0,90,180,270)) {
        $folder=Join-Path $repo "out/tests/fog-orientation-$angle"
        & $Python (Join-Path $repo 'tests/make_fog_fixture.py') $folder --leaf-canopy
        $file=Join-Path $folder 'room.gltf'
        $json=Get-Content $file -Raw | ConvertFrom-Json
        $r=$angle*[Math]::PI/180
        $json.nodes[0] | Add-Member -NotePropertyName rotation -NotePropertyValue @(0,[Math]::Sin($r/2),0,[Math]::Cos($r/2))
        $json | ConvertTo-Json -Depth 30 | Set-Content $file
        $x=.4*[Math]::Sin($r);$z=.4*[Math]::Cos($r)
        Run-Fixture "rotation-$angle" @{ART_SCENE_PATH=$folder;ART_VIEWER_CAMERA="$x,0,$z,$(-$angle),0";ART_SUN_AZIMUTH="$(((35+$angle+180)%360)-180)";ART_FOG='1';ART_FOG_DEBUG='1';ART_RT_VOLUME_SHADOWS='1';ART_RT_SHADOWS='0';ART_RT_REFLECTIONS='0';ART_RT_VOLUME_STRIDE='1';ART_FOG_SHADOW_SOFTNESS='0'}
        Run-Fixture "soft-rotation-$angle" @{ART_SCENE_PATH=$folder;ART_VIEWER_CAMERA="$x,0,$z,$(-$angle),0";ART_SUN_AZIMUTH="$(((35+$angle+180)%360)-180)";ART_FOG='1';ART_FOG_DEBUG='1';ART_RT_VOLUME_SHADOWS='1';ART_RT_SHADOWS='0';ART_RT_REFLECTIONS='0';ART_RT_VOLUME_STRIDE='1';ART_FOG_SHADOW_SOFTNESS='12'}
    }
    & $Python (Join-Path $repo 'tests/fog_orientation_capture_check.py') $captures
    if($LASTEXITCODE){throw 'Orientation image comparison failed'}
}

finally {
    foreach($key in $saved.Keys){[Environment]::SetEnvironmentVariable($key,$saved[$key],'Process')}
}
