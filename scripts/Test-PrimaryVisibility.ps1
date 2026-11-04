$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$base=Join-Path $repo 'out/tests/thin-sheet';$fixture=Join-Path $repo 'out/tests/primary-visibility'
python (Join-Path $repo 'tests/make_thin_fixture.py') $base
python (Join-Path $repo 'tests/make_primary_visibility_fixture.py') $fixture $base
if($LASTEXITCODE){throw 'Fixture generation failed'}
$settings=@{ART_FORCE_RT_FEATURES='0';ART_SCENE_PATH='';ART_VIEWER_CAPTURE='';ART_THIN_LIGHTING='1';ART_VIEWER_RESIZE_TEST='0';ART_CASCADE_SELF_TEST='0';ART_MESH_LOD='0';ART_SCENE_SETTINGS='0';ART_MATERIAL_OVERRIDES='';ART_VIEWER_CAMERA='0,-0.5,0.05,0,85';ART_VIEWER_WIDTH='640';ART_VIEWER_HEIGHT='480';ART_VIEWER_DURATION_MS='1000';ART_GPU_DEBUG='1';ART_VIEWER_HIDE_UI='1';ART_SKY='0';ART_FOG='0';ART_AO='off';ART_RT_SHADOWS='1';ART_RT_REFLECTIONS='1';ART_SHADOWS='1';ART_SUN_INTENSITY='3';ART_OCCLUSION_CULL='0';ART_VIEWER_SPIN_TEST='0';ART_BENCHMARK_FRAMES='0'}
$saved=@{}
try {
 foreach($key in $settings.Keys){$saved[$key]=[Environment]::GetEnvironmentVariable($key,'Process');[Environment]::SetEnvironmentVariable($key,$settings[$key],'Process')}
 foreach($name in @('reference','backface')){
  $env:ART_SCENE_PATH=Join-Path $fixture "$name.gltf";$env:ART_VIEWER_CAPTURE=Join-Path $repo "out/captures/primary-fixed-$name.ppm"
  $log=Join-Path $repo "out/captures/primary-fixed-$name.log"
  & (Join-Path $repo 'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe') *> $log
  if($LASTEXITCODE){throw "Viewer failed: $name"}
  if(Select-String $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION|Live ID3D12' -Quiet){throw "GPU validation failed: $log"}
  if(!(Select-String $log -Pattern 'Ray tracing: Hardware rays active' -Quiet)){throw "RT unavailable: $log"}
 }
 python (Join-Path $repo 'tests/primary_visibility_capture_check.py') (Join-Path $repo 'out/captures')
 if($LASTEXITCODE){throw 'Primary surface image check failed'}
}finally{foreach($key in $saved.Keys){[Environment]::SetEnvironmentVariable($key,$saved[$key],'Process')}}
