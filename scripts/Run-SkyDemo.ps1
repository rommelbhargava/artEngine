param([int]$Width=1280,[int]$Height=720,[uint32]$DurationMs=0,[string]$Python='python')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$viewer=Join-Path $repo 'out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe'
if(-not(Test-Path -LiteralPath $viewer -PathType Leaf)){throw 'Build art_viewer Release first'}
$room=Join-Path $repo 'out\tests\fog-room'
& $Python (Join-Path $repo 'tests\make_fog_fixture.py') $room
if($LASTEXITCODE){throw 'Could not generate the sky demo fixture'}
$settings=@{
    ART_SCENE_PATH=$room; ART_VIEWER_CAMERA='0,0.7,0.4,145,25'
    ART_VIEWER_WIDTH="$Width"; ART_VIEWER_HEIGHT="$Height"; ART_VIEWER_DURATION_MS="$DurationMs"
    ART_VIEWER_HIDE_UI='0'; ART_VIEWER_MOVE_SPEED='.08'; ART_VIEWER_CAPTURE=$null
    ART_VIEWER_SPIN_TEST='0'; ART_VIEWER_RESIZE_TEST='0'; ART_VIEWER_SHADOW_TEST='0'
    ART_VIEWER_LOCK_CAMERA='0'; ART_VIEWER_LOCK_VIEWPORT='0'; ART_CASCADE_SELF_TEST='0'
    ART_AO_DEBUG='0'; ART_AO_SELF_TEST='0'; ART_DEPTH_PREPASS='1'; ART_SHADOWS='1'
    ART_GRAPH_EXECUTOR='1'; ART_VSYNC='0'; ART_SUN_AZIMUTH='35'; ART_SUN_ELEVATION='55'; ART_SUN_INTENSITY='3'
    ART_SKY='1'; ART_SKY_REPLACE_IMPORTED='1'; ART_CLOUDS='1'; ART_SKY_TIME='-1'; ART_SKY_EXPOSURE='1'
    ART_SKY_RAYLEIGH='1'; ART_SKY_MIE='1'; ART_CLOUD_SHADOWS='1'; ART_CLOUD_COVERAGE='.45'
    ART_CLOUD_DENSITY='3'; ART_CLOUD_BASE='2000'; ART_CLOUD_THICKNESS='1000'; ART_CLOUD_SCALE='.8'
    ART_CLOUD_STEPS='32'; ART_CLOUD_WIND_SPEED='15'; ART_CLOUD_WIND_ANGLE='0'
    ART_SKY_ALTITUDE='100'; ART_SKY_METERS_PER_UNIT='1000'; ART_FOG='0'
    ART_FOG_DEBUG='0'
    ART_SETTINGS_FILE=(Join-Path $repo 'out\settings\sky-demo.json')
}
$saved=@{}
try {
    foreach($key in $settings.Keys){
        $saved[$key]=[Environment]::GetEnvironmentVariable($key,'Process')
        [Environment]::SetEnvironmentVariable($key,$settings[$key],'Process')
    }
    & $viewer
    if($LASTEXITCODE){throw "Sky demo exited with $LASTEXITCODE"}
}
finally {
    foreach($key in $saved.Keys){[Environment]::SetEnvironmentVariable($key,$saved[$key],'Process')}
}
