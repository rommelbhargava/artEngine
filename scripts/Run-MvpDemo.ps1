param(
    [ValidateSet('Debug','Release')][string]$Configuration = 'Release',
    [string]$Fixture = "$PSScriptRoot\..\tests\fixtures\gltf\triangle-punctual-lights.gltf"
)
$ErrorActionPreference='Stop'
$repoRoot=Split-Path $PSScriptRoot -Parent
$build=Join-Path $repoRoot 'out\build\windows-gltf-qhwi'
$cli=Join-Path $build "apps\cli\$Configuration\art_cli.exe"
$viewer=Join-Path $build "apps\viewer\$Configuration\art_viewer.exe"
$ao=Join-Path $build "apps\viewer\$Configuration\art_ambient_occlusion_gpu_check.exe"
$out=Join-Path $repoRoot "out\captures\mvp-demo"
New-Item -ItemType Directory -Force -Path $out | Out-Null
if(-not(Test-Path -LiteralPath $Fixture -PathType Leaf)){throw "Fixture not found: $Fixture"}
& cmake --build $build --config $Configuration --target art_cli art_viewer art_ambient_occlusion_gpu_check
if($LASTEXITCODE -ne 0){throw 'MVP demo build failed'}
$cliLog=Join-Path $out 'cli.log';$viewerLog=Join-Path $out 'viewer.log';$aoLog=Join-Path $out 'ao.log'
& $cli --import $Fixture --material-grid --feature shadows on --feature ao gtao --capture mvp-demo --inspect *> $cliLog
if($LASTEXITCODE -ne 0){throw "CLI demo failed; see $cliLog"}
$inspect=Get-Content -LiteralPath $cliLog | Where-Object {$_ -match '^\{"entities"'} | Select-Object -Last 1 | ConvertFrom-Json
if($inspect.entities -ne 25 -or $inspect.captures -ne 1){throw "CLI demo did not create the expected material grid/capture"}
$previous=@{}
$settings=@{ART_SCENE_PATH=$Fixture;ART_AO='gtao';ART_AO_TEMPORAL='1';ART_VIEWER_HIDE_UI='1';ART_VIEWER_WIDTH='640';ART_VIEWER_HEIGHT='360';ART_VIEWER_DURATION_MS='700';ART_VIEWER_CAPTURE=(Join-Path $out 'frame.ppm');ART_CAMERA_ROTATION_TEST='1';ART_VSYNC='0';ART_GRAPH_EXECUTOR='1'}
try { foreach($key in $settings.Keys){$previous[$key]=[Environment]::GetEnvironmentVariable($key,'Process');[Environment]::SetEnvironmentVariable($key,$settings[$key],'Process')}; & $viewer *> $viewerLog } finally { foreach($key in $previous.Keys){[Environment]::SetEnvironmentVariable($key,$previous[$key],'Process')} }
if($LASTEXITCODE -ne 0 -or -not(Test-Path (Join-Path $out 'frame.ppm'))){throw "Viewer demo failed; see $viewerLog"}
if(-not(Select-String -LiteralPath $viewerLog -Pattern 'glTF loaded|AO=GTAO|Camera rotation self-test passed|Rendered frame saved' -Quiet)){throw "Viewer demo evidence is incomplete; see $viewerLog"}
$aoSettings=@{ART_AO='off';ART_AO_TEMPORAL='1';ART_AO_REQUIRE_OCCLUSION='1';ART_GPU_DEBUG='1';ART_VSYNC='0'}
$previous=@{}
try { foreach($key in $aoSettings.Keys){$previous[$key]=[Environment]::GetEnvironmentVariable($key,'Process');[Environment]::SetEnvironmentVariable($key,$aoSettings[$key],'Process')}; & $ao *> $aoLog } finally { foreach($key in $previous.Keys){[Environment]::SetEnvironmentVariable($key,$previous[$key],'Process')} }
if($LASTEXITCODE -ne 0 -or -not(Select-String -LiteralPath $aoLog -Pattern 'AO mode-switch GPU self-test passed' -Quiet)){throw "AO mode-switch demo failed; see $aoLog"}
[ordered]@{fixture=$Fixture;configuration=$Configuration;cli_log=$cliLog;viewer_log=$viewerLog;ao_log=$aoLog;capture=(Join-Path $out 'frame.ppm');material_grid_entities=$inspect.entities;capture_count=$inspect.captures;ao_switch_without_restart=$true} | ConvertTo-Json | Set-Content (Join-Path $out 'manifest.json')
Get-Content (Join-Path $out 'manifest.json')
