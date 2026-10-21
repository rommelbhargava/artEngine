param([ValidateSet('Debug','Release')][string]$Configuration='Debug')
$ErrorActionPreference='Stop'
$repoRoot=Split-Path $PSScriptRoot -Parent
$build=Join-Path $repoRoot 'out\build\windows-gltf-qhwi'
& cmake --build $build --target art_ambient_occlusion_gpu_check --config $Configuration
if($LASTEXITCODE -ne 0){throw 'AO GPU fixture build failed'}
$fixture=Join-Path $build "apps\viewer\$Configuration\art_ambient_occlusion_gpu_check.exe"
<<<<<<< HEAD
$settings=@{ART_AO='off';ART_AO_FIXTURE=$null;ART_VIEWER_RESIZE_TEST=$null;ART_CASCADE_SELF_TEST=$null;
=======
$log=Join-Path $repoRoot "out\ambient-occlusion-$Configuration.log"
$settings=@{ART_AO='off';ART_VIEWER_RESIZE_TEST=$null;ART_CASCADE_SELF_TEST=$null;
>>>>>>> 0b7307c (Implement shared-depth SSAO and GTAO with GPU readback validation)
    ART_VIEWER_SHADOW_TEST=$null;ART_VIEWER_CAPTURE=$null;ART_GPU_DEBUG='1';ART_VSYNC='0'}
$previous=@{}
try {
    foreach($key in $settings.Keys){
        $previous[$key]=[Environment]::GetEnvironmentVariable($key,'Process')
        [Environment]::SetEnvironmentVariable($key,$settings[$key],'Process')
    }
<<<<<<< HEAD
    foreach($geometry in @('corner','plane','motion')) {
        $env:ART_AO_FIXTURE=$geometry
        $log=Join-Path $repoRoot "out\ambient-occlusion-$Configuration-$geometry.log"
        & $fixture *> $log
        if($LASTEXITCODE -ne 0){Get-Content -LiteralPath $log -Tail 30;throw "AO GPU fixture failed. See $log"}
        if(Select-String -LiteralPath $log -Pattern 'Graphics\[(Warning|Error)\]|D3D12 ERROR' -Quiet){throw "Graphics validation failed. See $log"}
        if(-not(Select-String -LiteralPath $log -Pattern 'AO (mode-switch|moving-camera) GPU self-test passed' -Quiet)){throw "AO readback verification did not run. See $log"}
        Get-Content -LiteralPath $log | Select-String 'AO readback|differing pixels|Shared linear depth|self-test passed|AO flight reprojection'
    }
=======
    & $fixture *> $log
    if($LASTEXITCODE -ne 0){Get-Content -LiteralPath $log -Tail 30;throw "AO GPU fixture failed. See $log"}
    if(Select-String -LiteralPath $log -Pattern 'Graphics\[(Warning|Error)\]|D3D12 ERROR' -Quiet){throw "Graphics validation failed. See $log"}
    if(-not(Select-String -LiteralPath $log -Pattern 'AO mode-switch GPU self-test passed' -Quiet)){throw "AO readback verification did not run. See $log"}
    Get-Content -LiteralPath $log | Select-String 'AO readback|differing pixels|Shared linear depth|self-test passed'
>>>>>>> 0b7307c (Implement shared-depth SSAO and GTAO with GPU readback validation)
} finally {
    foreach($key in $previous.Keys){[Environment]::SetEnvironmentVariable($key,$previous[$key],'Process')}
}
