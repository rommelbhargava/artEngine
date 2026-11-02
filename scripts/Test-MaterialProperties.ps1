$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$source=Join-Path $repo 'out/tests/thin-sheet';$root=Join-Path $repo 'out/tests/material-properties'
python (Join-Path $repo 'tests/make_thin_fixture.py') $source
python (Join-Path $repo 'tests/make_material_property_fixture.py') $root $source
if($LASTEXITCODE){throw 'Fixture generation failed'}
$env:ART_BENCHMARK_FRAMES='0';$env:ART_VIEWER_SPIN_TEST='0';$env:ART_VIEWER_RESIZE_TEST='0';$env:ART_CASCADE_SELF_TEST='0';
$env:ART_MATERIAL_OVERRIDES='';$env:ART_SCENE_SETTINGS='0';$env:ART_VIEWER_CAMERA='0,-0.5,0.05,0,85'
$env:ART_VIEWER_WIDTH='640';$env:ART_VIEWER_HEIGHT='480';$env:ART_VIEWER_DURATION_MS='1000';$env:ART_GPU_DEBUG='1'
$env:ART_VIEWER_HIDE_UI='1';$env:ART_SKY='0';$env:ART_FOG='0';$env:ART_AO='off';$env:ART_RT_SHADOWS='1';$env:ART_SHADOWS='1'
$env:ART_RT_REFLECTIONS='0';$env:ART_THIN_LIGHTING='1';$env:ART_OCCLUSION_CULL='1'
foreach($name in @('zero','quarter','full','red','blue','absorbed','textured')){
 $env:ART_SCENE_PATH=Join-Path $root "$name.gltf";$env:ART_VIEWER_CAPTURE=Join-Path $repo "out/captures/material-$name.ppm"
 $log=Join-Path $repo "out/captures/material-$name.log"
 & (Join-Path $repo 'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe') *> $log
 if($LASTEXITCODE){throw "$name failed"}
 if(Select-String $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION|Live ID3D12' -Quiet){throw "GPU validation: $log"}
}
python (Join-Path $repo 'tests/material_property_capture_check.py') (Join-Path $repo 'out/captures')
if($LASTEXITCODE){throw 'Material property image check failed'}
