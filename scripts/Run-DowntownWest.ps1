param(
    [string]$ScenePath = 'D:\git\thirdlife\gltf\downtownwest_complete\parts',
    [string]$MaterialProfile = (Join-Path $PSScriptRoot "..\config\materials\downtownwest.materials.gltf"),
    [int]$Width = 1920,
    [int]$Height = 1080,
    [uint32]$DurationMs = 0,
    [switch]$VSync,
    [switch]$NoShadows,
    [switch]$NoCulling,
    [switch]$NoLocalLights,
    [switch]$NoClusters,
    [switch]$RayTracing,
    [switch]$NoSavedSettings
)
$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path $PSScriptRoot -Parent
$viewerPath = Join-Path $repoRoot 'out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe'
if (-not (Test-Path -LiteralPath $ScenePath -PathType Container)) { throw "Scene folder not found: $ScenePath" }
if (-not (Test-Path -LiteralPath $viewerPath -PathType Leaf)) { throw 'Build art_viewer Release first; see docs/downtownwest.md.' }
$settings = @{
    ART_MATERIAL_OVERRIDES = $MaterialProfile
    ART_SCENE_PATH = $ScenePath
    ART_VIEWER_WIDTH = "$Width"
    ART_VIEWER_HEIGHT = "$Height"
    ART_VIEWER_DURATION_MS = "$DurationMs"
    ART_VIEWER_CAMERA = '-0.06974,-0.00514,-0.12833,0,-5'
    ART_VIEWER_MOVE_SPEED = '0.0015'
    ART_VSYNC = $(if ($VSync) {'1'} else {'0'})
    ART_GRAPH_EXECUTOR = '1'
    ART_CLUSTERED_LIGHTING = $(if ($NoClusters) {'0'} else {'1'})
    ART_LOCAL_LIGHTS = $(if ($NoLocalLights) {'0'} else {'1'})
    ART_FRUSTUM_CULLING = $(if ($NoCulling) {'0'} else {'1'})
    ART_SHADOWS = $(if ($NoShadows) {'0'} else {'1'})
    ART_FORCE_RT_FEATURES = $(if ($RayTracing) {'1'} else {$env:ART_FORCE_RT_FEATURES})
    ART_RT_SHADOWS = $(if ($RayTracing) {'1'} else {$env:ART_RT_SHADOWS})
    ART_RT_REFLECTIONS = $(if ($RayTracing) {'1'} else {$env:ART_RT_REFLECTIONS})
    ART_RT_VOLUME_SHADOWS = $(if ($RayTracing) {'1'} else {$env:ART_RT_VOLUME_SHADOWS})
    ART_SCENE_SETTINGS = $(if ($NoSavedSettings) {'0'} else {$env:ART_SCENE_SETTINGS})
    # AO distances use normalized scene units; the city needs a smaller radius
    # than Sponza. Preserve explicit caller overrides.
    ART_AO_RADIUS = $(if ($env:ART_AO_RADIUS) {$env:ART_AO_RADIUS} else {'0.0015'})
    ART_AO_BIAS = $(if ($env:ART_AO_BIAS) {$env:ART_AO_BIAS} else {'0.00002'})
    ART_VIEWER_LOCK_CAMERA = $null
    ART_VIEWER_LOCK_VIEWPORT = $null
    ART_GPU_DEBUG = $null
    ART_VIEWER_CAPTURE = $null
    ART_VIEWER_SHADOW_TEST = $null
    ART_VIEWER_RESIZE_TEST = $null
}
$previous = @{}
try {
    foreach ($key in $settings.Keys) {
        $previous[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
        if ($null -eq $settings[$key]) {
            Remove-Item -LiteralPath ("Env:" + $key) -ErrorAction SilentlyContinue
        } else {
            [Environment]::SetEnvironmentVariable($key, $settings[$key], 'Process')
        }
    }
    & $viewerPath
    if ($LASTEXITCODE -ne 0) { throw "Viewer exited with code $LASTEXITCODE" }
}
finally {
    foreach ($key in $previous.Keys) {
        if ($null -eq $previous[$key]) {
            Remove-Item -LiteralPath ("Env:" + $key) -ErrorAction SilentlyContinue
        } else {
            [Environment]::SetEnvironmentVariable($key, $previous[$key], 'Process')
        }
    }
}
