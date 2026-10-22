param([ValidateSet('Debug','Release')][string]$Configuration='Debug')
$ErrorActionPreference='Stop'
$repoRoot=Split-Path $PSScriptRoot -Parent
$build=Join-Path $repoRoot 'out\build\windows-gltf-qhwi'
& cmake --build $build --config $Configuration --target art_viewer art_qhwi_capabilities_check
if($LASTEXITCODE -ne 0){throw 'Capability targets failed to build'}
$bin=Join-Path $build "apps\viewer\$Configuration"
& (Join-Path $bin 'art_qhwi_capabilities_check.exe')
if($LASTEXITCODE -ne 0){throw 'Capability contract checks failed'}
$settings=@{ART_GPU_DEBUG='1';ART_SCENE_PATH='nonexistent-capability-test.gltf';ART_ENVIRONMENT_PATH='nonexistent-capability-test.hdr'}
$previous=@{}
try {
    foreach($key in $settings.Keys){
        $previous[$key]=[Environment]::GetEnvironmentVariable($key,'Process')
        [Environment]::SetEnvironmentVariable($key,$settings[$key],'Process')
    }
    $report=Join-Path $repoRoot "out\QHWI capabilities $Configuration.json"
    $log=Join-Path $repoRoot "out\qhwi-capabilities-$Configuration.log"
    & (Join-Path $bin 'art_viewer.exe') --capabilities $report *> $log
    if($LASTEXITCODE -ne 0){throw "Capability query failed: $log"}
    if(Select-String -LiteralPath $log -Pattern 'Graphics\[(Warning|Error)\]|D3D12 ERROR|Baking|glTF loaded' -Quiet){throw "Capability query validation failed: $log"}
    $data=Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
    if($data.schema_version -ne 1 -or $data.backend -ne 'QHWI D3D12'){throw 'Invalid capability report identity'}
    foreach($field in @('graphics_queue','compute_on_graphics_queue','ray_queries','ray_pipelines','mesh_shaders','shader_float16')){
        if($data.native_device.$field -isnot [bool]){throw "Missing native boolean: $field"}
    }
    if(-not $data.native_device.graphics_queue -or $data.native_device.max_texture_dimension_2d -lt 1){throw 'Missing baseline device capabilities'}
    $formats=@{};foreach($format in $data.formats){$formats[$format.name]=$format}
    foreach($name in @('D32Float','R32Float','R32Uint','R8Unorm','RGBA32Float','RGBA8Unorm')){
        if(-not $formats.ContainsKey($name)){throw "Missing format: $name"}
    }
    if($formats.D32Float.storage_write){throw 'D32 incorrectly advertised as a UAV'}
    if(-not $formats.R32Uint.shader_read){throw 'R32Uint Load/Gather support incorrectly rejected'}
    if($formats.R32Uint.sample_operation){throw 'Integer filtered sampling incorrectly advertised'}
    if(-not $data.execution_checks.integer_gather_tested -or -not $data.execution_checks.integer_gather_passed){throw 'Integer Gather execution/readback failed'}
    if($data.viewer.ddgi -or $data.shared_rhi_bridge.ray_queries -or $data.viewer.diffuse_gi_fallback -ne 'IBL'){
        throw 'Native ray support must not imply integrated DDGI/shared ray API'
    }
    Write-Host "Capability GPU check passed: native ray queries=$($data.native_device.ray_queries), XeGTAO=$($data.viewer.xegtao); DDGI gated."
    Write-Host "Report: $report"
} finally {
    foreach($key in $previous.Keys){[Environment]::SetEnvironmentVariable($key,$previous[$key],'Process')}
}
