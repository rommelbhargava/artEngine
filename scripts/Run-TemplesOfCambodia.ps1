param(
    [string]$ScenePath = 'D:\GLTFs\TemplesOfCambodia_01_01_Exterior\TemplesOfCambodia_01_01_Exterior.gltf',
    [int]$Width = 1920,
    [int]$Height = 1080,
    [uint32]$DurationMs = 0,
    [switch]$VSync,
    [switch]$NoShadows,
    [switch]$NoCulling,
    [switch]$NoLocalLights,
    [switch]$NoClusters
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path $PSScriptRoot -Parent
$viewerPath = Join-Path $repoRoot 'out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe'

if (-not (Test-Path -LiteralPath $ScenePath -PathType Leaf)) { throw "Scene file not found: $ScenePath" }
if (-not (Test-Path -LiteralPath $viewerPath -PathType Leaf)) { throw 'Build art_viewer Release first; see docs/temples-of-cambodia.md.' }

$progressPath = Join-Path ([System.IO.Path]::GetDirectoryName($ScenePath)) 'progress.json'
if (Test-Path -LiteralPath $progressPath -PathType Leaf) {
    $progress = Get-Content -LiteralPath $progressPath -Raw | ConvertFrom-Json
    if ($progress.actors_processed -lt $progress.actor_count) {
        Write-Warning ("The Temples export is incomplete: batch {0}/{1}, {2}/{3} actors processed. The viewer will load every available part, but the scene will be sparse until export completes." -f $progress.batch, $progress.batches, $progress.actors_processed, $progress.actor_count)
    }
}

$settings = @{
    ART_SCENE_PATH = $ScenePath
    ART_VIEWER_WIDTH = "$Width"
    ART_VIEWER_HEIGHT = "$Height"
    ART_VIEWER_DURATION_MS = "$DurationMs"
    ART_VSYNC = $(if ($VSync) {'1'} else {'0'})
    ART_GRAPH_EXECUTOR = '1'
    ART_CLUSTERED_LIGHTING = $(if ($NoClusters) {'0'} else {'1'})
    ART_LOCAL_LIGHTS = $(if ($NoLocalLights) {'0'} else {'1'})
    ART_FRUSTUM_CULLING = $(if ($NoCulling) {'0'} else {'1'})
    ART_SHADOWS = $(if ($NoShadows) {'0'} else {'1'})
    ART_TEXTURE_MAX_DIM = '512'
    ART_SCENE_SCALE = '10'
    ART_VIEWER_CAMERA = '0,1,24,0,-4.58'
    ART_VIEWER_MOVE_SPEED = '0.5'
    ART_VIEWER_FAR = '60'
    ART_SHADOW_DISTANCE = '15'
    ART_VIEWER_LOCK_CAMERA = $null
    ART_VIEWER_LOCK_VIEWPORT = $null
    ART_GPU_DEBUG = $null
    ART_VIEWER_CAPTURE = $null
}

$previous = @{}
try {
    foreach ($key in $settings.Keys) {
        $previous[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
        if ($null -eq $settings[$key]) { Remove-Item -LiteralPath ("Env:" + $key) -ErrorAction SilentlyContinue }
        else { [Environment]::SetEnvironmentVariable($key, $settings[$key], 'Process') }
    }
    & $viewerPath
    if ($LASTEXITCODE -ne 0) { throw "Viewer exited with code $LASTEXITCODE" }
}
finally {
    foreach ($key in $previous.Keys) {
        if ($null -eq $previous[$key]) { Remove-Item -LiteralPath ("Env:" + $key) -ErrorAction SilentlyContinue }
        else { [Environment]::SetEnvironmentVariable($key, $previous[$key], 'Process') }
    }
}
