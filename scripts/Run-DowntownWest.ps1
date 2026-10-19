param(
    [string]$ScenePath = 'D:\git\thirdlife\gltf\downtownwest_complete\parts',
    [int]$Width = 1920,
    [int]$Height = 1080,
    [uint32]$DurationMs = 0,
    [switch]$VSync,
    [switch]$NoShadows,
    [switch]$NoCulling,
    [switch]$NoLocalLights,
    [switch]$NoClusters,
    [ValidateRange(64,8192)]
    [int]$TextureMaxDimension = 512,
    [string]$LogPath,
    [switch]$NoLog
)
$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path $PSScriptRoot -Parent
$viewerPath = Join-Path $repoRoot 'out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe'
if (-not (Test-Path -LiteralPath $ScenePath -PathType Container)) { throw "Scene folder not found: $ScenePath" }
if (-not (Test-Path -LiteralPath $viewerPath -PathType Leaf)) { throw 'Build art_viewer Release first; see docs/downtownwest.md.' }
if (-not $NoLog -and [string]::IsNullOrWhiteSpace($LogPath)) {
    $LogPath = Join-Path $repoRoot ('out\logs\DowntownWest-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.log')
}
if (-not $NoLog) {
    $logDirectory = Split-Path -Parent $LogPath
    if ($logDirectory) { New-Item -ItemType Directory -Force -Path $logDirectory | Out-Null }
}
$settings = @{
    ART_SCENE_PATH = $ScenePath
    ART_TEXTURE_MAX_DIM = "$TextureMaxDimension"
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
    if ($NoLog) {
        & $viewerPath
    } else {
        "artEngine Downtown West launch $(Get-Date -Format o)" | Tee-Object -FilePath $LogPath
        "ScenePath=$ScenePath Width=$Width Height=$Height VSync=$VSync Shadows=$(-not $NoShadows) Culling=$(-not $NoCulling)" | Tee-Object -FilePath $LogPath -Append
        $outputLogPath = $LogPath + '.stdout'
        $errorLogPath = $LogPath + '.stderr'
        Remove-Item -LiteralPath $outputLogPath,$errorLogPath -Force -ErrorAction SilentlyContinue
        $viewer = Start-Process -FilePath $viewerPath -WorkingDirectory $repoRoot -PassThru -Wait -RedirectStandardOutput $outputLogPath -RedirectStandardError $errorLogPath
        if (Test-Path -LiteralPath $outputLogPath) {
            Get-Content -LiteralPath $outputLogPath | Tee-Object -FilePath $LogPath -Append
            Remove-Item -LiteralPath $outputLogPath -Force
        }
        if (Test-Path -LiteralPath $errorLogPath) {
            Get-Content -LiteralPath $errorLogPath | Tee-Object -FilePath $LogPath -Append
            Remove-Item -LiteralPath $errorLogPath -Force
        }
        $global:LASTEXITCODE = $viewer.ExitCode
        "Viewer exit code: $($viewer.ExitCode)" | Tee-Object -FilePath $LogPath -Append
        Write-Host "Viewer log: $LogPath"
    }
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
