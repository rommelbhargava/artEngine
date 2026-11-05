param([string]$Python='python', [string]$Viewer='')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$viewer=if($Viewer){$Viewer}else{Join-Path $repo 'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe'}
$fixture=Join-Path $repo 'out/tests/half-fog-fixture'
$captures=Join-Path $repo 'out/captures/half-fog'
New-Item -ItemType Directory -Force -Path $captures | Out-Null
& $Python (Join-Path $repo 'tests/make_fog_fixture.py') $fixture --leaf-canopy
if($LASTEXITCODE){throw 'Fixture generation failed'}
$defaults=@{ART_SCENE_PATH=(Join-Path $fixture 'room.gltf');ART_SCENE_SETTINGS='0';ART_FORCE_RT_FEATURES='0';ART_MATERIAL_OVERRIDES='';ART_VIEWER_CAMERA='0,0,0.4,0,0';ART_VIEWER_WIDTH='641';ART_VIEWER_HEIGHT='361';ART_VIEWER_DURATION_MS='1000';ART_VIEWER_HIDE_UI='1';ART_VIEWER_LOCK_CAMERA='1';ART_VIEWER_LOCK_VIEWPORT='1';ART_VIEWER_SPIN_TEST='0';ART_VIEWER_RESIZE_TEST='0';ART_BENCHMARK_FRAMES='0';ART_GPU_DEBUG='1';ART_GRAPH_EXECUTOR='1';ART_VSYNC='0';ART_DEPTH_PREPASS='1';ART_AO='off';ART_SKY='0';ART_FOG='1';ART_SHADOWS='1';ART_SUN_AZIMUTH='35';ART_SUN_ELEVATION='55';ART_SUN_INTENSITY='3';ART_RT_SHADOWS='1';ART_RT_REFLECTIONS='1';ART_RT_VOLUME_SHADOWS='1';ART_RT_REFLECTION_SAMPLES='1';ART_RT_VOLUME_STRIDE='2';ART_RT_DISTANCE='2';ART_FOG_COUNT='1';ART_FOG_SIZE='.65';ART_FOG_DISTANCE='.35';ART_FOG_DENSITY='2';ART_FOG_COLOR='.9,.85,.7';ART_FOG_AMBIENT='.015';ART_FOG_SUN_GAIN='6';ART_FOG_ANISOTROPY='.1';ART_FOG_STEPS='64';ART_FOG_SUN_SHADOWS='1';ART_FOG_DEBUG='0';ART_FOG_HALF_RES='0';ART_VIEWER_CAPTURE=''}
$saved=@{}
try {
 foreach($key in $defaults.Keys){$saved[$key]=[Environment]::GetEnvironmentVariable($key,'Process');[Environment]::SetEnvironmentVariable($key,$defaults[$key],'Process')}
 foreach($mode in @('full','half')){
  $env:ART_FOG_HALF_RES=if($mode -eq 'half'){'1'}else{'0'}
  $env:ART_VIEWER_CAPTURE=Join-Path $captures "$mode.ppm"
  $log=Join-Path $captures "$mode.log"
  & $viewer *> $log
  if($LASTEXITCODE){throw "$mode viewer exited $LASTEXITCODE"}
  if(Select-String -Path $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION|Live ID3D12' -Quiet){throw "$mode GPU validation failed"}
  if(-not (Select-String -Path $log -Pattern 'Ray lighting: ready=1, shadows=1, reflections=1, volume=1' -Quiet)){throw "$mode ray features unavailable"}
 }
 & $Python (Join-Path $repo 'tests/half_fog_capture_check.py') $captures
 if($LASTEXITCODE){throw 'Fog capture comparison failed'}
} finally {foreach($key in $saved.Keys){[Environment]::SetEnvironmentVariable($key,$saved[$key],'Process')}}
