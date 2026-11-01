$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$viewer=Join-Path $repo 'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe'
$root=Join-Path $repo 'out/captures/visibility'
New-Item -ItemType Directory -Force $root | Out-Null
$fixture=Join-Path $repo 'out/tests/occlusion'
python (Join-Path $repo 'tests/make_rt_fixture.py') $fixture --occlusion
if($LASTEXITCODE){throw 'Fixture generation failed'}
$env:ART_SCENE_PATH=$fixture;$env:ART_SCENE_SETTINGS='0';$env:ART_VIEWER_HIDE_UI='1'
$env:ART_VIEWER_WIDTH='640';$env:ART_VIEWER_HEIGHT='360';$env:ART_VIEWER_DURATION_MS='1000'
$env:ART_GPU_DEBUG='1';$env:ART_RT_SHADOWS='0';$env:ART_RT_REFLECTIONS='0';$env:ART_RT_VOLUME_SHADOWS='0'
$env:ART_FOG='0';$env:ART_SKY='0';$env:ART_AO='ssao';$env:ART_MESH_LOD='0';$env:ART_DEPTH_PREPASS='1'
$env:ART_VIEWER_SPIN_TEST='0';$env:ART_VIEWER_RESIZE_TEST='0';$env:ART_CASCADE_SELF_TEST='0'
$cameras=@('0,0.04,0.4,0,-12','0.4,0.04,0,-90,-12','0,0.04,-0.4,180,-12','-0.4,0.04,0,90,-12')
for($i=0;$i -lt $cameras.Count;++$i){
    $env:ART_VIEWER_CAMERA=$cameras[$i]
    foreach($mode in @('0','1')){
        $env:ART_OCCLUSION_CULL=$mode;$name="view-$i-$mode"
        $env:ART_VIEWER_CAPTURE=Join-Path $root "$name.ppm"
        & $viewer *> (Join-Path $root "$name.log")
        if($LASTEXITCODE){throw "$name exited $LASTEXITCODE"}
        if(Select-String -Path (Join-Path $root "$name.log") -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION|Live ID3D12' -Quiet){throw "$name GPU validation error"}
    }
    if((Get-FileHash (Join-Path $root "view-$i-0.ppm")).Hash -ne (Get-FileHash (Join-Path $root "view-$i-1.ppm")).Hash){throw "Occlusion changed view $i"}
    Write-Output "Occlusion reference view ${i}: exact image match"
}
$text=Get-Content (Join-Path $root 'view-0-1.log') -Raw
if($text -notmatch 'GPU occlusion: samples=\d+, kept=(\d+)/(\d+)' -or [long]$Matches[1] -ge [long]$Matches[2]){throw 'Hidden instance was not culled'}
Write-Output 'Hidden instance culled; four cardinal views match reference'

