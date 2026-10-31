param([string]$Python='python')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$viewer=Join-Path $repo 'out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe'
$fixtures=Join-Path $repo ('out\tests\settings-'+[Guid]::NewGuid().ToString('N'))
$room=Join-Path $fixtures 'room'
$json=Join-Path $fixtures 'scene.json'
& $Python (Join-Path $repo 'tests\make_fog_fixture.py') $room
if($LASTEXITCODE){throw 'Settings fixture generation failed'}
$settings=@{
    ART_SCENE_PATH=$room; ART_SETTINGS_FILE=$json; ART_SCENE_SETTINGS='1'
    ART_VIEWER_CAMERA='0,0.7,0.4,0,40'; ART_VIEWER_WIDTH='640'; ART_VIEWER_HEIGHT='360'
    ART_VIEWER_DURATION_MS='1500'; ART_VIEWER_HIDE_UI='1'; ART_VIEWER_SPIN_TEST='0'
    ART_VIEWER_RESIZE_TEST='0'; ART_VIEWER_SHADOW_TEST='0'; ART_CASCADE_SELF_TEST='0'
    ART_VIEWER_LOCK_CAMERA='0'; ART_VIEWER_LOCK_VIEWPORT='0'; ART_VIEWER_CAPTURE=$null
    ART_AO='off'; ART_AO_DEBUG='0'; ART_AO_SELF_TEST='0'; ART_DEPTH_PREPASS='1'; ART_GPU_DEBUG='1'
    ART_SKY='1'; ART_CLOUDS='1'; ART_SKY_TIME='0'; ART_CLOUD_COVERAGE='.31'
    ART_FOG='1'; ART_FOG_SIZE='.02'; ART_FOG_DISTANCE='.01'; ART_FOG_COUNT='1'
    ART_FOG_DENSITY='50'; ART_SHADOWS='1'; ART_GRAPH_EXECUTOR='1'; ART_VSYNC='0'
    ART_FOG_DEBUG='0'; ART_FOG_SHADOW_SOFTNESS='4'
}
$previous=@{}
function Run-Viewer([string]$Name) {
    $env:ART_VIEWER_CAPTURE=Join-Path $fixtures "$Name.ppm"
    $log=Join-Path $fixtures "$Name.log"
    $oldPreference=$ErrorActionPreference
    try {
        # Windows PowerShell treats native stderr as ErrorRecords. A malformed
        # JSON diagnostic is expected here; the process exit code decides success.
        $ErrorActionPreference='Continue'
        & $viewer *> $log
        $runResult=$LASTEXITCODE
    }
    finally {$ErrorActionPreference=$oldPreference}
    if($runResult){throw "Settings viewer $Name failed: $log"}
    if(Select-String -Path $log -Pattern 'D3D12 (ERROR|WARNING)|CORRUPTION' -Quiet){throw "Validation error: $log"}
}
try {
    foreach($key in $settings.Keys){$previous[$key]=[Environment]::GetEnvironmentVariable($key,'Process');[Environment]::SetEnvironmentVariable($key,$settings[$key],'Process')}
    Run-Viewer 'first'
    if(-not(Test-Path -LiteralPath $json)){throw 'Viewer did not create settings JSON'}
    $values=Get-Content -LiteralPath $json -Raw | ConvertFrom-Json
    if([Math]::Abs($values.sky.coverage-.31) -gt .0001 -or $values.fog.boxes.Count -ne 1){throw 'Initial live settings were not saved'}
    $env:ART_CLOUD_COVERAGE='.9';$env:ART_VIEWER_CAMERA='0,0.7,0.4,180,-10';$env:ART_FOG='0'
    Run-Viewer 'reloaded'
    if(-not(Select-String -Path (Join-Path $fixtures 'reloaded.log') -Pattern 'Scene settings loaded:' -Quiet)){throw 'Settings were not loaded'}
    & $Python -c "from pathlib import Path; p=Path(__import__('sys').argv[1]); assert (p/'first.ppm').read_bytes()==(p/'reloaded.ppm').read_bytes(), 'Reload did not restore the same rendered view'" $fixtures
    if($LASTEXITCODE){throw 'Reloaded render differs'}
    $values.sky.coverage=.75;$values.fog.boxes=@()
    $values | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $json -Encoding UTF8
    $env:ART_FOG='1'
    Run-Viewer 'edited'
    $after=Get-Content -LiteralPath $json -Raw | ConvertFrom-Json
    if([Math]::Abs($after.sky.coverage-.75) -gt .0001 -or $after.fog.boxes.Count -ne 0){throw 'Edited JSON did not load or deleted fog reappeared'}
    & $Python -c "from pathlib import Path; p=Path(__import__('sys').argv[1]); assert (p/'edited.ppm').read_bytes()!=(p/'first.ppm').read_bytes(), 'Edited settings had no rendered effect'" $fixtures
    if($LASTEXITCODE){throw 'Edited JSON did not affect the render'}
    [System.IO.File]::WriteAllText($json,'{broken')
    Run-Viewer 'malformed'
    if([System.IO.File]::ReadAllText($json) -ne '{broken'){throw 'Malformed settings were overwritten'}
    if(-not(Select-String -Path (Join-Path $fixtures 'malformed.log') -Pattern 'Autosave paused:' -Quiet)){throw 'Malformed settings were not reported'}
    Write-Output "Settings create/save/reload/render checks passed. Files: $fixtures"
}
finally {
    foreach($key in $previous.Keys){[Environment]::SetEnvironmentVariable($key,$previous[$key],'Process')}
}
