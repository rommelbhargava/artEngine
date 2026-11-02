param([string]$Viewer,[string]$Label='umbrella-compare',[int]$RayShadows=1,[int]$RayReflections=1,[string]$Camera='-0.07271,-0.00571,-0.14557,0,65')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
if(!$Viewer){$Viewer=Join-Path $repo 'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe'}
$settings=@{
 ART_MATERIAL_OVERRIDES=(Join-Path $repo 'config/materials/downtownwest.materials.gltf')
 ART_SCENE_PATH='D:\git\thirdlife\gltf\downtownwest_complete\parts';ART_SCENE_SETTINGS='0'
 ART_VIEWER_CAMERA=$Camera;ART_VIEWER_WIDTH='960';ART_VIEWER_HEIGHT='720'
 ART_VIEWER_DURATION_MS='1000';ART_VIEWER_HIDE_UI='1';ART_SKY='0';ART_FOG='0';ART_AO='off'
 ART_RT_SHADOWS="$RayShadows";ART_RT_REFLECTIONS="$RayReflections";ART_RT_VOLUME_SHADOWS='0';ART_RT_REFLECTION_GAIN='1';ART_RT_REFLECTION_SAMPLES='4'
 ART_GPU_DEBUG='1';ART_MESH_LOD='0';ART_OCCLUSION_CULL='0';ART_BENCHMARK_FRAMES='0';ART_VIEWER_SPIN_TEST='0'
 ART_VIEWER_CAPTURE=(Join-Path $repo "out/captures/$Label.ppm")
}
$saved=@{}
try {
 foreach($key in $settings.Keys){$saved[$key]=[Environment]::GetEnvironmentVariable($key,'Process');[Environment]::SetEnvironmentVariable($key,$settings[$key],'Process')}
 $log=Join-Path $repo "out/captures/$Label.log"
 & $Viewer *> $log
 if($LASTEXITCODE){throw "Viewer failed; $log"}
 if(Select-String $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION|Live ID3D12' -Quiet){throw "GPU validation failed; $log"}
 Write-Output "Captured $Label"
}finally{foreach($key in $saved.Keys){[Environment]::SetEnvironmentVariable($key,$saved[$key],'Process')}}
