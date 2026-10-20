#Requires -Version 5.1
<#
.SYNOPSIS
  Configure and build the Summer Carnival '92: Recca Windows recompilation.

.DESCRIPTION
  Requires a legally obtained Recca ROM, CMake 3.20+, Python 3.11+, and a
  Visual Studio C++ workload (or another CMake generator with a C11 compiler).
  Generated code, the ROM and the built executable stay in the build directory.
  Nothing here redistributes or embeds the ROM.

.PARAMETER Rom
  Path to a clean "Summer Carnival '92 - Recca (Japan)" NES image.

.PARAMETER BuildDir
  Build directory, relative to this script. Default: build-window.

.PARAMETER Configuration
  Release (default) or Debug.

.PARAMETER Generator
  CMake generator. Detected automatically when omitted.

.PARAMETER Headless
  Build the headless test host instead of the SDL window host.

.PARAMETER Clean
  Delete the build directory before configuring.

.PARAMETER AllowUnverifiedRom
  Build even when the ROM payload hash is not the known clean Recca dump.
  Useful only for deliberately modified or debugging images.

.EXAMPLE
  .\build.ps1 -Rom "C:\roms\Summer Carnival '92 - Recca (Japan).nes"
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Rom,

    [string]$BuildDir = "build-window",

    [ValidateSet("Release", "Debug", "RelWithDebInfo", "MinSizeRel")]
    [string]$Configuration = "Release",

    [string]$Generator = "",

    [switch]$Headless,

    [switch]$Clean,

    [switch]$AllowUnverifiedRom
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

function Fail([string]$Message) {
    Write-Host ""
    Write-Host "BUILD ERROR: $Message" -ForegroundColor Red
    exit 1
}

$root = $PSScriptRoot
if (-not $root) { $root = (Get-Location).Path }

Write-Host "============================================================"
Write-Host " Summer Carnival '92: Recca - Windows recompilation"
Write-Host "============================================================"
Write-Host "Project : $root"
Write-Host "Build   : $BuildDir"
Write-Host "Config  : $Configuration"
Write-Host ""

# ---------------------------------------------------------------- ROM check
if (-not (Test-Path -LiteralPath $Rom -PathType Leaf)) {
    Fail "ROM not found: $Rom"
}
$romItem = Get-Item -LiteralPath $Rom
if ($romItem.Length -ne 262160) {
    Write-Host "Warning: expected a 262,160-byte iNES image; this file is $($romItem.Length) bytes." -ForegroundColor Yellow
}
Write-Host "ROM     : $($romItem.FullName)"
Write-Host "SHA-256 : $((Get-FileHash -LiteralPath $Rom -Algorithm SHA256).Hash)"

# The clean Recca dump is identified by the payload after the 16-byte iNES
# header, so iNES 1.0 and NES 2.0 header variants are both accepted.
$expectedPayload = "86174A611F526C54E1B08FC102D0867E9F8D3EDB564DFAD845A12414216459EA"
$romBytes = [System.IO.File]::ReadAllBytes($romItem.FullName)
if ($romBytes.Length -ge 16 -and
    $romBytes[0] -eq 0x4E -and $romBytes[1] -eq 0x45 -and
    $romBytes[2] -eq 0x53 -and $romBytes[3] -eq 0x1A) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $payloadHash = [System.BitConverter]::ToString(
            $sha.ComputeHash($romBytes, 16, $romBytes.Length - 16)).Replace("-", "")
    } finally {
        $sha.Dispose()
    }
    Write-Host "Payload : $payloadHash"
    if ($payloadHash -ne $expectedPayload) {
        if (-not $AllowUnverifiedRom) {
            Fail "This is not the supported clean Recca dump (payload SHA-256 mismatch). Use a clean image, or pass -AllowUnverifiedRom to build anyway."
        }
        Write-Host "Warning: building an unverified ROM because -AllowUnverifiedRom was set." -ForegroundColor Yellow
    }
} elseif (-not $AllowUnverifiedRom) {
    Fail "This file is not a headered iNES/NES 2.0 image. Use a clean Recca dump, or pass -AllowUnverifiedRom to build anyway."
}
Write-Host ""

# -------------------------------------------------------------- locate CMake
$cmake = $null
$cmakeCommand = Get-Command cmake.exe -ErrorAction SilentlyContinue
if ($cmakeCommand) {
    $cmake = $cmakeCommand.Source
}
if (-not $cmake) {
    $candidates = @(
        (Join-Path $env:ProgramFiles "CMake\bin\cmake.exe"),
        (Join-Path ${env:ProgramFiles(x86)} "CMake\bin\cmake.exe")
    )
    foreach ($candidate in $candidates) {
        if ($candidate -and (Test-Path -LiteralPath $candidate)) { $cmake = $candidate; break }
    }
}
if (-not $cmake) {
    Fail "CMake was not found. Install CMake 3.20 or newer and put cmake.exe on PATH."
}
Write-Host "CMake   : $cmake"

# ---------------------------------------------------------- locate generator
$helpText = & $cmake --help 2>&1 | Out-String
if (-not $Generator) {
    $preferred = @(
        "Visual Studio 18 2026",
        "Visual Studio 17 2022",
        "Visual Studio 16 2019",
        "Visual Studio 15 2017"
    )
    foreach ($candidate in $preferred) {
        if ($helpText -match [regex]::Escape($candidate)) {
            $Generator = $candidate
            break
        }
    }
}
if (-not $Generator) {
    if ($helpText -match "Ninja") {
        $Generator = "Ninja"
    } else {
        Fail "No supported Visual Studio generator was found. Install the Desktop development with C++ workload, or pass -Generator."
    }
}
Write-Host "Generator: $Generator"

$generatorArgs = @()
if ($Generator -like "Visual Studio *") {
    $generatorArgs = @("-G", $Generator, "-A", "x64")
} else {
    $generatorArgs = @("-G", $Generator)
}

# ------------------------------------------------------------- build folder
$buildPath = $BuildDir
if (-not [System.IO.Path]::IsPathRooted($buildPath)) {
    $buildPath = Join-Path $root $buildPath
}
if ($Clean -and (Test-Path -LiteralPath $buildPath)) {
    Write-Host "Removing previous build directory..."
    Remove-Item -LiteralPath $buildPath -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $buildPath | Out-Null

# --------------------------------------------------------------- configure
Write-Host ""
Write-Host "[1/2] Configuring CMake (this also generates the recompiled C code)..."
$configureArgs = @(
    "-S", $root,
    "-B", $buildPath
) + $generatorArgs + @(
    "-DNESRECOMP_ROM=$($romItem.FullName)",
    "-DNESRECOMP_HEADLESS=$(if ($Headless) { 'ON' } else { 'OFF' })"
)
& $cmake @configureArgs
if ($LASTEXITCODE -ne 0) {
    Fail "CMake configuration failed. Review the messages above."
}

# ------------------------------------------------------------------- build
Write-Host ""
Write-Host "[2/2] Building $Configuration..."
& $cmake --build $buildPath --config $Configuration --parallel
if ($LASTEXITCODE -ne 0) {
    Fail "Compilation failed. Review the messages above."
}

# ------------------------------------------------------------------ verify
$exe = Join-Path $buildPath "$Configuration\ReccaRecomp.exe"
if (-not (Test-Path -LiteralPath $exe)) {
    $exe = Join-Path $buildPath "ReccaRecomp.exe"
}
if (-not (Test-Path -LiteralPath $exe)) {
    Fail "The build reported success but ReccaRecomp.exe was not found in $buildPath."
}

Write-Host ""
Write-Host "Build complete." -ForegroundColor Green
Write-Host "Game executable: $exe"
Write-Host ""
Write-Host "Launch it from ReccaLauncher.exe, or run:"
Write-Host "  `"$exe`" `"$($romItem.FullName)`""
exit 0
