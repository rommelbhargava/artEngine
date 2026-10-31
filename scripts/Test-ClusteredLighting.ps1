param([ValidateSet('Debug','Release')][string]$Configuration='Debug')
$ErrorActionPreference='Stop'
$repoRoot=Split-Path $PSScriptRoot -Parent
$fixture=Join-Path $repoRoot "out\build\windows-gltf-qhwi\apps\viewer\$Configuration\art_local_lighting_gpu_check.exe"
$captures=Join-Path $repoRoot "out\captures\clusters-$Configuration"
New-Item -ItemType Directory -Path $captures -Force | Out-Null
$settings=@{
    ART_SCENE_SETTINGS='0'
    ART_IBL='0'; ART_IBL_FIXTURE=$null; ART_ENVIRONMENT_PATH=$null; ART_SUN_INTENSITY=$null; ART_AMBIENT=$null;
    ART_VIEWER_CAMERA='0,0,2,0,0'; ART_VIEWER_WIDTH='1920'; ART_VIEWER_HEIGHT='1080'
    ART_VIEWER_LOCK_CAMERA='1'; ART_VIEWER_LOCK_VIEWPORT='1'; ART_VIEWER_DURATION_MS='700'
    ART_MEMORY_FIXTURE_MISMATCH=$null; ART_MEMORY_FIXTURE_ABORT=$null; ART_MEMORY_FIXTURE_FAIL=$null; ART_GRAPH_EXECUTOR='1'; ART_CLUSTERED_LIGHTING='1'; ART_SHADOWS='0'; ART_LOCAL_LIGHTS='1'; ART_VIEWER_CAPTURE=$null
    ART_LIGHT_FIXTURE_MODE=$null; ART_VIEWER_SHADOW_TEST=$null; ART_VIEWER_RESIZE_TEST=$null
    ART_GPU_DEBUG='1'; ART_FRUSTUM_CULLING='1'; ART_VSYNC='0'
}
$previous=@{}
try {
    foreach($key in $settings.Keys) {
        $previous[$key]=[Environment]::GetEnvironmentVariable($key,'Process')
        if($null -eq $settings[$key]) {Remove-Item -LiteralPath ("Env:"+$key) -ErrorAction SilentlyContinue}
        else {[Environment]::SetEnvironmentVariable($key,$settings[$key],'Process')}
    }
    foreach($mode in @('off','point','spot','outside-range','outside-cone','near-plane','boundary','overflow','sparse-16','sparse-64')) {
        foreach($clustered in @('0','1')) {
            $env:ART_LIGHT_FIXTURE_MODE=$mode
            $env:ART_CLUSTERED_LIGHTING=$clustered
            $prefix="cluster-$mode-$clustered"
            $env:ART_VIEWER_CAPTURE=Join-Path $captures "$prefix.ppm"
            & $fixture *> (Join-Path $captures "$prefix.log")
            if($LASTEXITCODE -ne 0) {throw "GPU fixture failed: $prefix"}
            if(Select-String -LiteralPath (Join-Path $captures "$prefix.log") -Pattern 'Graphics\[(Warning|Error)\]') {throw "Graphics validation failed: $prefix"}
        }
    }
    & python (Join-Path $repoRoot 'tests\verify_clustered_lighting.py') $captures
    if($LASTEXITCODE -ne 0) {throw 'Clustered capture comparison failed'}
} finally {
    foreach($key in $previous.Keys) {
        if($null -eq $previous[$key]) {Remove-Item -LiteralPath ("Env:"+$key) -ErrorAction SilentlyContinue}
        else {[Environment]::SetEnvironmentVariable($key,$previous[$key],'Process')}
    }
}
