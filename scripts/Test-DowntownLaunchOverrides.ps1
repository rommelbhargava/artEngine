$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$source='D:\git\thirdlife\gltf\downtownwest_complete\parts\artEngine.settings.json'
$copy=Join-Path $repo 'out/tests/downtown-launch-settings.json'
New-Item -ItemType Directory -Force (Split-Path $copy) | Out-Null
Copy-Item -LiteralPath $source -Destination $copy -Force
$before=(Get-FileHash -LiteralPath $copy).Hash
$saved=[Environment]::GetEnvironmentVariable('ART_SETTINGS_FILE','Process')
try {
 $env:ART_SETTINGS_FILE=$copy
 $log=Join-Path $repo 'out/captures/downtown-launch-override.log'
 & (Join-Path $PSScriptRoot 'Run-DowntownWest.ps1') -RayTracing -DurationMs 1000 -Width 640 -Height 360 *> $log
 if($LASTEXITCODE){throw 'Downtown viewer failed; inspect launch log'}
 if(!(Select-String $log -Pattern 'Material profile coverage: 132/132' -Quiet)){throw 'Material profile did not load'}
 if(!(Select-String $log -Pattern 'Ray lighting: ready=1, shadows=1, reflections=1, volume=1' -Quiet)){throw 'Explicit ray-tracing switch was overridden'}
 if((Get-FileHash -LiteralPath $copy).Hash -ne $before){throw 'Launch override unexpectedly changed saved settings'}
 Write-Output 'Downtown saved-settings override: RT shadows/reflections enabled; saved settings unchanged'
}finally{[Environment]::SetEnvironmentVariable('ART_SETTINGS_FILE',$saved,'Process')}
