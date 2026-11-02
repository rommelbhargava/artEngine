param([string]$Label='performance',[uint32]$Frames=360,[switch]$NoLod,[switch]$NoOcclusion,[switch]$NoDrawPrep)
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$log=Join-Path $repo "out/captures/$Label.log"
$settings=@{
 ART_MATERIAL_OVERRIDES=(Join-Path $repo 'config/materials/downtownwest.materials.gltf')
 ART_SCENE_PATH='D:\git\thirdlife\gltf\downtownwest_complete\parts';ART_SCENE_SETTINGS='0'
 ART_VIEWER_CAMERA='-0.06974,-0.00514,-0.12833,0,-5';ART_VIEWER_WIDTH='640';ART_VIEWER_HEIGHT='360'
 ART_VIEWER_DURATION_MS='0';ART_BENCHMARK_FRAMES="$Frames";ART_VIEWER_HIDE_UI='1';ART_GPU_DEBUG='1'
 ART_RT_SHADOWS='1';ART_RT_REFLECTIONS='1';ART_RT_VOLUME_SHADOWS='1';ART_RT_REFLECTION_SAMPLES='4'
 ART_FOG='1';ART_SKY='1';ART_AO='ssao';ART_AO_RADIUS='.0015';ART_AO_BIAS='.00002';ART_VSYNC='0'
 ART_VIEWER_RESIZE_TEST='0';ART_CASCADE_SELF_TEST='0';ART_CASCADE_DEMAND_TEST='0';ART_VIEWER_SHADOW_TEST='0'
 ART_MESH_LOD=$(if($NoLod){'0'}else{'1'});ART_OCCLUSION_CULL=$(if($NoOcclusion){'0'}else{'1'})
 ART_DRAW_PREP=$(if($NoDrawPrep){'0'}else{'1'});ART_VIEWER_CAPTURE=(Join-Path $repo "out/captures/$Label.ppm")
}
$saved=@{}
try {
 foreach($key in $settings.Keys){$saved[$key]=[Environment]::GetEnvironmentVariable($key,'Process');[Environment]::SetEnvironmentVariable($key,$settings[$key],'Process')}
 & (Join-Path $repo 'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe') *> $log
 if($LASTEXITCODE){throw "Viewer exited $LASTEXITCODE; $log"}
 $text=Get-Content $log -Raw
 if($text -match 'D3D12 (ERROR|WARNING)|CORRUPTION|Live ID3D12'){throw "GPU validation failed: $log"}
 if($text -notmatch 'Final camera: [^,]+,[^,]+,[^,]+,([\d.eE+-]+),' -or [double]$Matches[1] -lt 6.28){throw 'Incomplete camera rotation'}
 if($text -notmatch "Frame throughput: $Frames frames"){throw 'Incomplete frame path'}
 Get-Content $log -Tail 24
} finally {foreach($key in $saved.Keys){[Environment]::SetEnvironmentVariable($key,$saved[$key],'Process')}}
