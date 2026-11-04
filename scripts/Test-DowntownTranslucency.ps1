$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$cameras=Get-Content (Join-Path $repo 'config/materials/downtownwest-test-cameras.json') -Raw | ConvertFrom-Json
$previous=[Environment]::GetEnvironmentVariable('ART_THIN_LIGHTING','Process')
try {
 foreach($name in @('blue','leaf')){
  foreach($mode in @('1','0')){
   $env:ART_THIN_LIGHTING=$mode
   $label=if($mode -eq '1'){"translucency-fast-$name"}else{"translucency-$name-off"}
   & (Join-Path $PSScriptRoot 'Compare-Umbrella.ps1') -Label $label -Camera $cameras.$name
   $log=Join-Path $repo "out/captures/$label.log"
   if(!(Select-String $log -Pattern 'Material profile coverage: 132/132' -Quiet)){throw "Profile coverage failed: $label"}
   if(!(Select-String $log -Pattern 'Ray lighting: ready=1, shadows=1, reflections=1' -Quiet)){throw "RT disabled: $label"}
  }
 }
 python (Join-Path $repo 'tests/downtown_translucency_capture_check.py') (Join-Path $repo 'out/captures')
 if($LASTEXITCODE){throw 'Downtown transmission comparison failed'}
}finally{[Environment]::SetEnvironmentVariable('ART_THIN_LIGHTING',$previous,'Process')}
