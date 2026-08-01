param(
    [ValidateSet("3dsx")]
    [string]$Format = "3dsx",

    [string]$BuildDir = "build-3ds",
    [string]$DistDir = "dist/3ds",
    [string]$Target = "BaldBaller3D",
    [switch]$Clean
)

$ErrorActionPreference = "Stop"

function Resolve-RepoPath([string]$Path) {
    if ([System.IO.Path]::IsPathRooted($Path)) {
        return $Path
    }

    return Join-Path (Join-Path $PSScriptRoot "..") $Path
}

function Add-PathEntry([string]$Path) {
    if (-not (Test-Path $Path)) {
        return
    }

    $entries = $env:PATH -split [System.IO.Path]::PathSeparator
    if ($entries -notcontains $Path) {
        $env:PATH = "$Path$([System.IO.Path]::PathSeparator)$env:PATH"
    }
}

function Fail([string]$Message) {
    Write-Host "ERROR: $Message" -ForegroundColor Red
    exit 1
}

function Require-Command([string]$Name) {
    $command = Get-Command $Name -ErrorAction SilentlyContinue
    if (-not $command) {
        Fail "Required command '$Name' was not found on PATH. Install devkitPro 3DS support, then run this script again."
    }
    return $command.Source
}

$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
$buildPath = Resolve-RepoPath $BuildDir
$distPath = Resolve-RepoPath $DistDir

if (-not $env:DEVKITPRO -and (Test-Path "C:\devkitPro")) {
    $env:DEVKITPRO = "C:\devkitPro"
}

if (-not $env:DEVKITARM -and $env:DEVKITPRO) {
    $candidateDevkitArm = Join-Path $env:DEVKITPRO "devkitARM"
    if (Test-Path $candidateDevkitArm) {
        $env:DEVKITARM = $candidateDevkitArm
    }
}

if ($env:DEVKITPRO) {
    Add-PathEntry (Join-Path $env:DEVKITPRO "tools/bin")
}

if ($env:DEVKITARM) {
    Add-PathEntry (Join-Path $env:DEVKITARM "bin")
}

if (-not $env:DEVKITPRO) {
    Fail "DEVKITPRO is not set and C:\devkitPro was not found. Install devkitPro with 3DS support first."
}

if (-not $env:DEVKITARM) {
    Fail "DEVKITARM is not set and '$env:DEVKITPRO\devkitARM' was not found. Install devkitARM through devkitPro first."
}

$cmake = Require-Command "cmake"
$compiler = Require-Command "arm-none-eabi-g++"
$smdhTool = Require-Command "smdhtool"
$threeDsxTool = Require-Command "3dsxtool"

if ($Clean -and (Test-Path $buildPath)) {
    Remove-Item -LiteralPath $buildPath -Recurse -Force
}

New-Item -ItemType Directory -Force -Path $distPath | Out-Null

$ninja = Get-Command ninja -ErrorAction SilentlyContinue
$configureArgs = @(
    "-S", $repoRoot.Path,
    "-B", $buildPath,
    "-DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/devkitarm-3ds.cmake",
    "-DTHREEDS_BUILD_TESTS=OFF"
)

if ($ninja) {
    $configureArgs += @("-G", "Ninja")
}

Write-Host "Using DEVKITPRO=$env:DEVKITPRO"
Write-Host "Using compiler=$compiler"
Write-Host "Using smdhtool=$smdhTool"
Write-Host "Using 3dsxtool=$threeDsxTool"

& $cmake @configureArgs
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

& $cmake --build $buildPath --target "${Target}_3dsx"
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

$artifact = Join-Path $buildPath "$Target.$Format"
if (-not (Test-Path $artifact)) {
    Fail "Expected artifact was not generated: $artifact"
}

$distArtifact = Join-Path $distPath "$Target.$Format"
Copy-Item -LiteralPath $artifact -Destination $distArtifact -Force
$resolvedDistArtifact = Resolve-Path $distArtifact

$smdh = Join-Path $buildPath "$Target.smdh"
if (Test-Path $smdh) {
    Copy-Item -LiteralPath $smdh -Destination (Join-Path $distPath "$Target.smdh") -Force
}

Write-Host "Built $($resolvedDistArtifact.Path)"
Write-Host "Open this file in your 3DS emulator."
