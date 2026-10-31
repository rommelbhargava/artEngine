param([string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.6')
$ErrorActionPreference = 'Stop'
$projectPath = 'C:\Users\rommel\Documents\Unreal Projects\MyProject3\MyProject3.uproject'
$scriptPath = Join-Path $PSScriptRoot 'run_complete_cambodia.py'
$editorPath = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$running = Get-CimInstance Win32_Process -Filter "Name = 'UnrealEditor-Cmd.exe'" |
    Where-Object { $_.CommandLine -like '*run_complete_cambodia.py*' }
if ($running) { throw 'The complete-level export is already running.' }
& $editorPath $projectPath '-EnablePlugins=HDRIBackdrop' "-ExecutePythonScript=$scriptPath" '-unattended' '-nosplash' '-abslog=D:\GLTFs\CompleteLevelExport.log'
if ($LASTEXITCODE -ne 0) { throw "Unreal exited with code $LASTEXITCODE. Rerun to resume completed batches." }
$progressPath = 'D:\GLTFs\TemplesOfCambodia_01_01_Exterior\progress.json'
if (!(Test-Path $progressPath) -or (Get-Content $progressPath -Raw | ConvertFrom-Json).phase -ne 'complete') {
    throw 'Export did not complete. Check CompleteLevelExport.log and run-error.json.'
}
Write-Output 'Complete: D:\GLTFs\TemplesOfCambodia_01_01_Exterior\TemplesOfCambodia_01_01_Exterior.gltf'
