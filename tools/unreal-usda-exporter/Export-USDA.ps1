param(
    [Parameter(Mandatory=$true)][string]$UProject,
    [string]$Output,
    [string]$Editor,
    [string]$Level,
    [int]$LodMin = 0,
    [int]$LodMax = 7,
    [int]$TextureSize = 1024,
    [string[]]$Plugin = @(),
    [switch]$ListLevels,
    [switch]$Force,
    [string]$Python
)
$ErrorActionPreference = 'Stop'
if (-not $Python) {
    $pythonCandidates = @(Get-Command py,python,python3 -All -ErrorAction SilentlyContinue |
        Where-Object { $_.Source -notlike '*\Microsoft\WindowsApps\*' } |
        Select-Object -ExpandProperty Source -Unique)
    $bundledPython = Join-Path $env:USERPROFILE '.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
    if (Test-Path -LiteralPath $bundledPython) { $pythonCandidates += $bundledPython }
    foreach ($pythonCandidate in $pythonCandidates) {
        try {
            & $pythonCandidate -c 'import sys; raise SystemExit(0 if sys.version_info >= (3, 9) else 1)' 2>$null
            if ($LASTEXITCODE -eq 0) { $Python = $pythonCandidate; break }
        } catch { }
    }
    if (-not $Python) { throw 'Python 3.9+ is required. Pass -Python PATH_TO_PYTHON_EXE.' }
}
$launcherArgs = @((Join-Path $PSScriptRoot 'export_usda.py'), '--uproject', $UProject,
                  '--lod-min', "$LodMin", '--lod-max', "$LodMax", '--texture-size', "$TextureSize")
if ($Output) { $launcherArgs += @('--output', $Output) }
if ($Editor) { $launcherArgs += @('--editor', $Editor) }
if ($Level) { $launcherArgs += @('--level', $Level) }
foreach ($pluginName in $Plugin) { $launcherArgs += @('--plugin', $pluginName) }
if ($ListLevels) { $launcherArgs += '--list-levels' }
if ($Force) { $launcherArgs += '--force' }
& $Python @launcherArgs
exit $LASTEXITCODE
