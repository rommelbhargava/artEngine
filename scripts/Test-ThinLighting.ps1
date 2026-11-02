$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$fixture=Join-Path $repo 'out/tests/thin-sheet'
python (Join-Path $repo 'tests/make_thin_fixture.py') $fixture
if($LASTEXITCODE){throw 'Thin fixture generation failed'}
$env:ART_MATERIAL_OVERRIDES='';$env:ART_MATERIAL_ROOT=''
$env:ART_SCENE_PATH=Join-Path $fixture 'mirror.gltf';$env:ART_SCENE_SETTINGS='0'
$env:ART_VIEWER_CAMERA='0,-0.5,0.05,0,85';$env:ART_VIEWER_WIDTH='640';$env:ART_VIEWER_HEIGHT='480';$env:ART_VIEWER_DURATION_MS='1000'
$env:ART_OCCLUSION_CULL='1';$env:ART_GPU_DEBUG='1';$env:ART_VIEWER_HIDE_UI='1';$env:ART_SKY='0';$env:ART_FOG='0';$env:ART_AO='off'
$env:ART_RT_SHADOWS='1';$env:ART_RT_REFLECTIONS='0';$env:ART_SUN_AZIMUTH='35';$env:ART_SUN_ELEVATION='55';$env:ART_SUN_INTENSITY='3'
foreach($case in @('off','on','unshadowed')){
 $env:ART_THIN_LIGHTING=$(if($case -eq 'off'){'0'}else{'1'})
 $env:ART_SHADOWS=$(if($case -eq 'unshadowed'){'0'}else{'1'})
 $env:ART_VIEWER_CAPTURE=Join-Path $repo "out/captures/thin-$case.ppm"
 $log=Join-Path $repo "out/captures/thin-$case.log"
 & (Join-Path $repo 'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe') *> $log
 if($LASTEXITCODE){throw "Thin test failed: $log"}
 if(Select-String $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION|Live ID3D12' -Quiet){throw "GPU validation: $log"}
}
$leaf=Join-Path $repo 'out/tests/thin-leaves'
python (Join-Path $repo 'tests/make_thin_leaves.py') $leaf
$env:ART_SCENE_PATH=Join-Path $leaf 'room.gltf';$env:ART_VIEWER_CAMERA='0,0,0.1,0,85';$env:ART_SHADOWS='1'
foreach($mode in @('0','1')){
 $env:ART_THIN_LIGHTING=$mode;$env:ART_VIEWER_CAPTURE=Join-Path $repo "out/captures/thin-leaves-$mode.ppm"
 $log=Join-Path $repo "out/captures/thin-leaves-$mode.log"
 & (Join-Path $repo 'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe') *> $log
 if($LASTEXITCODE){throw "Leaf test failed: $log"}
 if(Select-String $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION|Live ID3D12' -Quiet){throw "Leaf GPU validation: $log"}
}
python (Join-Path $repo 'tests/thin_capture_check.py') (Join-Path $repo 'out/captures')
if($LASTEXITCODE){throw 'Thin lighting image check failed'}
