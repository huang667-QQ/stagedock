param(
    [string[]]$Targets = @('LumeShell', 'LumeLauncher', 'LumeIconHost', 'LumeMinimizeHost', 'LumeMinimizeHook', 'lume-mpv-stream'),
    [switch]$DeployPortable
)
$ErrorActionPreference = 'Stop'
chcp 65001 | Out-Null

$repoRoot = $PSScriptRoot
$srcDir = Join-Path $repoRoot 'native-rebuild'
$rel = Join-Path $repoRoot 'build-artifacts\native-rebuild\release'

Push-Location $srcDir
try {
    cmake --preset windows-release -DLUME_LITE_LOW_MEMORY=ON
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)" }
    cmake --build --preset windows-release --target @Targets
    if ($LASTEXITCODE -ne 0) { throw "CMake build failed ($LASTEXITCODE)" }
} finally {
    Pop-Location
}

if ($DeployPortable) {
    $dst = Join-Path $repoRoot 'dist\StageDock'
    New-Item -ItemType Directory -Force -Path $dst | Out-Null
    $shellExe = Join-Path $rel 'LumeShell.exe'
    if (Test-Path $shellExe) {
        Copy-Item $shellExe -Destination (Join-Path $dst 'StageDock.exe') -Force
    }
    foreach ($f in @('LumeLauncher.exe','LumeIconHost.exe','LumeMinimizeHost64.exe','LumeMinimizeHook64.dll','lume-mpv-stream.dll','WebView2Loader.dll','WebView2-LICENSE.txt','WebView2-NOTICE.txt')) {
        $p = Join-Path $rel $f
        if (Test-Path $p) { Copy-Item $p -Destination $dst -Force }
    }
    foreach ($d in @('ui','taskbar-runtime','wallpaper-runtime','Assets')) {
        $p = Join-Path $rel $d
        if (Test-Path $p) {
            $td = Join-Path $dst $d
            if (Test-Path $td) { Remove-Item -Recurse -Force $td }
            Copy-Item $p -Destination $td -Recurse -Force
        }
    }
    Write-Host "Deployed portable build to: $dst"
}
Write-Host "Build completed: $rel"
