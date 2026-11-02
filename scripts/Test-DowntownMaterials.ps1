$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$cameras=Get-Content (Join-Path $repo 'config/materials/downtownwest-test-cameras.json') -Raw | ConvertFrom-Json
foreach($view in @('blue','grey','yellow','leaf')){
 & (Join-Path $PSScriptRoot 'Compare-Umbrella.ps1') -Label "authored-$view" -Camera $cameras.$view
 $log=Join-Path $repo "out/captures/authored-$view.log"
 if(!(Select-String $log -Pattern 'Material profile coverage: 132/132 exact identities matched' -Quiet)){throw "Incomplete material coverage: $view"}
 Write-Output "Downtown $view material capture passed"
}
