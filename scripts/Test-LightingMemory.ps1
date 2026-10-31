param([ValidateSet('Debug','Release')][string]$Configuration='Debug')
$ErrorActionPreference='Stop'
$repoRoot=Split-Path $PSScriptRoot -Parent
$fixture=Join-Path $repoRoot "out\build\windows-gltf-qhwi\apps\viewer\$Configuration\art_local_lighting_gpu_check.exe"
$captures=Join-Path $repoRoot "out\captures\memory-$Configuration"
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
    $native=Join-Path $repoRoot "out\build\windows-gltf-qhwi\apps\viewer\$Configuration\art_qhwi_frame_memory_check.exe"
    $env:ART_LIGHT_FIXTURE_MODE='point'
    foreach($mode in @('native','budget','recording-abort','mismatch')) {
        $env:ART_MEMORY_FIXTURE_MISMATCH=$(if($mode -eq 'mismatch'){'1'}else{'0'})
        $env:ART_MEMORY_FIXTURE_FAIL=$(if($mode -eq 'budget'){'1'}else{'0'})
        $env:ART_MEMORY_FIXTURE_ABORT=$(if($mode -eq 'recording-abort'){'1'}else{'0'})
        $program=$(if($mode -eq 'native'){$native}else{$fixture})
        $output=Join-Path $captures "$mode.log"
        $errors=Join-Path $captures "$mode.error.log"
        $start=New-Object System.Diagnostics.ProcessStartInfo
        $start.FileName=$program; $start.WorkingDirectory=$repoRoot
        $start.UseShellExecute=$false; $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true; $start.RedirectStandardError=$true
        $process=New-Object System.Diagnostics.Process
        $process.StartInfo=$start
        if(-not $process.Start()) {throw "Could not start memory test: $mode"}
        $stdout=$process.StandardOutput.ReadToEndAsync()
        $stderr=$process.StandardError.ReadToEndAsync()
        if(-not $process.WaitForExit(30000)) {$process.Kill();throw "Memory test timed out: $mode"}
        [System.IO.File]::WriteAllText($output,$stdout.Result)
        [System.IO.File]::WriteAllText($errors,$stderr.Result)
        $expected=$(if($mode -eq 'native'){0}else{1})
        if($process.ExitCode -ne $expected) {throw "Unexpected exit code for $mode : $($process.ExitCode)"}
        $log=(Get-Content -LiteralPath $output -Raw)+(Get-Content -LiteralPath $errors -Raw)
        if($log -match 'Graphics\[(Warning|Error)\]') {throw "GPU validation failed: $mode"}
        if($mode -eq 'native' -and $log -notmatch 'QHWI memory checks passed') {throw 'Native lifetime test did not complete'}
        if($mode -eq 'budget' -and ($log -notmatch 'allocation failure cleanup: native handles=0' -or $log -notmatch 'GPU memory budget exceeded')) {throw 'Budget cleanup was not verified'}
        if($mode -eq 'recording-abort' -and ($log -notmatch 'Injected recording failure after a submitted frame' -or $log -notmatch 'Shared lighting memory released: live=0, pending=0, native handles=0')) {throw 'Submitted-frame cleanup was not verified'}
        if($mode -eq 'mismatch' -and ($log -notmatch 'Lighting memory buffers do not match renderer configuration' -or $log -notmatch 'Shared lighting memory released: live=0, pending=0, native handles=0')) {throw 'Mismatched allocation cleanup was not verified'}
        Write-Output "Lighting memory test passed: $mode"
    }
} finally {
    foreach($key in $previous.Keys) {
        if($null -eq $previous[$key]) {Remove-Item -LiteralPath ("Env:"+$key) -ErrorAction SilentlyContinue}
        else {[Environment]::SetEnvironmentVariable($key,$previous[$key],'Process')}
    }
}
