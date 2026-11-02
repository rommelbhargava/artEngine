$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$root=Join-Path $repo 'out/tests/downtown-materials'
python (Join-Path $repo 'tests/make_downtown_material_fixtures.py') 'D:/git/thirdlife/gltf/downtownwest_complete/parts' $root (Join-Path $repo 'config/materials/downtownwest.materials.gltf')
if($LASTEXITCODE){throw 'Material fixture preparation failed'}
$env:ART_BENCHMARK_FRAMES='0';$env:ART_VIEWER_SPIN_TEST='0';$env:ART_VIEWER_RESIZE_TEST='0';$env:ART_CASCADE_SELF_TEST='0';
$env:ART_MATERIAL_OVERRIDES='';$env:ART_SCENE_SETTINGS='0';$env:ART_VIEWER_CAMERA='0.1,-0.1,0.15,0,65'
$env:ART_VIEWER_WIDTH='640';$env:ART_VIEWER_HEIGHT='480';$env:ART_VIEWER_DURATION_MS='1000';$env:ART_VIEWER_HIDE_UI='1'
$env:ART_SKY='0';$env:ART_FOG='0';$env:ART_AO='off';$env:ART_GPU_DEBUG='1';$env:ART_SHADOWS='1';$env:ART_RT_SHADOWS='1';$env:ART_RT_REFLECTIONS='0'
foreach($color in @('blue','grey','yellow')){
 $env:ART_SCENE_PATH=Join-Path $root "$color/scene.gltf"
 foreach($enabled in @('0','1')){
  $env:ART_THIN_LIGHTING=$enabled;$env:ART_VIEWER_CAPTURE=Join-Path $repo "out/captures/variant-$color-$enabled.ppm"
  $log=Join-Path $repo "out/captures/variant-$color-$enabled.log"
  & (Join-Path $repo 'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe') *> $log
  if($LASTEXITCODE){throw "Variant failed: $color $enabled"}
  if(Select-String $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION|Live ID3D12' -Quiet){throw "GPU validation: $log"}
 }
}
python (Join-Path $repo 'tests/downtown_variant_capture_check.py') (Join-Path $repo 'out/captures')
if($LASTEXITCODE){throw 'Variant image check failed'}
