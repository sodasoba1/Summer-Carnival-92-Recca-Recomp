#Requires -Version 5.1
<#
.SYNOPSIS
  Stage and package the ROM-free Recca Windows source release.

.DESCRIPTION
  Copies only source, documentation, licenses, test routes, the framework
  sources, and the prebuilt launcher into dist\Recca-Windows-ROM-Free.
  It does not copy the ROM, generated game_cyc*.c files, build directories,
  ReccaRecomp.exe, logs, screenshots, or launcher.ini.

  The staged tree is checked for ROM/generated-code markers before the ZIP is
  created. The resulting archive is dist\Recca-Windows-ROM-Free.zip.
#>
[CmdletBinding()]
param(
    [string]$StageDir = "dist\Recca-Windows-ROM-Free",
    [string]$ZipPath = "dist\Recca-Windows-ROM-Free.zip"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $root) { $root = (Get-Location).Path }

function Resolve-UnderRoot([string]$Path) {
    if ([System.IO.Path]::IsPathRooted($Path)) { return $Path }
    return Join-Path $root $Path
}

function Copy-Tree {
    param(
        [string]$Source,
        [string]$Destination,
        [string[]]$ExcludeDirs = @(),
        [string[]]$ExcludeFiles = @()
    )
    if (-not (Test-Path -LiteralPath $Source)) {
        throw "Missing source directory: $Source"
    }
    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
    foreach ($item in Get-ChildItem -LiteralPath $Source -Force) {
        if ($item.PSIsContainer) {
            if ($ExcludeDirs -contains $item.Name) { continue }
            if ($item.Name -eq "__pycache__") { continue }
            Copy-Tree -Source $item.FullName -Destination (Join-Path $Destination $item.Name) `
                -ExcludeDirs $ExcludeDirs -ExcludeFiles $ExcludeFiles
        } else {
            if ($ExcludeFiles -contains $item.Name) { continue }
            if ($item.Extension -eq ".pyc") { continue }
            Copy-Item -LiteralPath $item.FullName -Destination (Join-Path $Destination $item.Name) -Force
        }
    }
}

$stage = Resolve-UnderRoot $StageDir
$zip = Resolve-UnderRoot $ZipPath
$dist = Split-Path -Parent $stage
New-Item -ItemType Directory -Force -Path $dist | Out-Null

Write-Host "Staging ROM-free release in $stage"
if (Test-Path -LiteralPath $stage) {
    Remove-Item -LiteralPath $stage -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $stage | Out-Null

# ---------------------------------------------------------------- root files
$rootFiles = @(
    "README.md",
    "RELEASE_NOTES.md",
    "LICENSE",
    "THIRD_PARTY_NOTICES.md",
    ".gitignore",
    "CMakeLists.txt",
    "game.toml",
    "cyc_seeds.txt",
    "build.ps1",
    "ReccaLauncher.exe"
)
foreach ($name in $rootFiles) {
    $source = Join-Path $root $name
    if (-not (Test-Path -LiteralPath $source)) { throw "Missing release file: $source" }
    Copy-Item -LiteralPath $source -Destination (Join-Path $stage $name) -Force
}

# ------------------------------------------------------------------- launcher
$launcher = Join-Path $stage "launcher"
New-Item -ItemType Directory -Force -Path $launcher | Out-Null
foreach ($name in @("CMakeLists.txt", "ReccaLauncher.cpp", "ReccaLauncher.rc", "resource.h", "recca.ico")) {
    Copy-Item -LiteralPath (Join-Path $root "launcher\$name") -Destination (Join-Path $launcher $name) -Force
}

# ---------------------------------------------------------------------- tests
Copy-Tree -Source (Join-Path $root "tests") -Destination (Join-Path $stage "tests")

# ----------------------------------------------------------------------- docs
Copy-Tree -Source (Join-Path $root "docs") -Destination (Join-Path $stage "docs")

# ------------------------------------------------------------------- licenses
Copy-Tree -Source (Join-Path $root "licenses") -Destination (Join-Path $stage "licenses")

# --------------------------------------------------------------- framework
$framework = Join-Path $stage "framework"
New-Item -ItemType Directory -Force -Path $framework | Out-Null
foreach ($name in @("LICENSE", "README.md")) {
    Copy-Item -LiteralPath (Join-Path $root "framework\$name") -Destination (Join-Path $framework $name) -Force
}
Copy-Tree -Source (Join-Path $root "framework\common") -Destination (Join-Path $framework "common")
Copy-Tree -Source (Join-Path $root "framework\recompiler") -Destination (Join-Path $framework "recompiler")

$runner = Join-Path $framework "runner"
New-Item -ItemType Directory -Force -Path $runner | Out-Null
foreach ($name in @("CMakeLists.txt", "recomp_net.cmake", "runner.cmake", "HDPACK.md")) {
    Copy-Item -LiteralPath (Join-Path $root "framework\runner\$name") -Destination (Join-Path $runner $name) -Force
}
Copy-Tree -Source (Join-Path $root "framework\runner\include") -Destination (Join-Path $runner "include")
Copy-Tree -Source (Join-Path $root "framework\runner\src") -Destination (Join-Path $runner "src")
Copy-Tree -Source (Join-Path $root "framework\runner\cyc") -Destination (Join-Path $runner "cyc") -ExcludeDirs @("tests")

# SDL2: x64 runtime and development files only.
$sdlSource = Join-Path $root "framework\runner\external\SDL2"
$sdlDest = Join-Path $runner "external\SDL2"
New-Item -ItemType Directory -Force -Path $sdlDest | Out-Null
foreach ($name in @("BUGS.txt", "COPYING.txt", "README-SDL.txt", "README.txt", "WhatsNew.txt")) {
    Copy-Item -LiteralPath (Join-Path $sdlSource $name) -Destination (Join-Path $sdlDest $name) -Force
}
Copy-Tree -Source (Join-Path $sdlSource "cmake") -Destination (Join-Path $sdlDest "cmake")
Copy-Tree -Source (Join-Path $sdlSource "include") -Destination (Join-Path $sdlDest "include")
Copy-Tree -Source (Join-Path $sdlSource "lib\x64") -Destination (Join-Path $sdlDest "lib\x64")

# The configure-time bridge (prepare_project.py) is the only script the build
# needs. Keep cyc_verify.py as an optional coverage helper.
$tools = Join-Path $framework "tools\cyc"
New-Item -ItemType Directory -Force -Path $tools | Out-Null
foreach ($name in @("prepare_project.py", "cyc_verify.py")) {
    Copy-Item -LiteralPath (Join-Path $root "framework\tools\cyc\$name") -Destination (Join-Path $tools $name) -Force
}

# ------------------------------------------------------------------- recomp-ui
$ui = Join-Path $stage "recomp-ui"
New-Item -ItemType Directory -Force -Path $ui | Out-Null
foreach ($name in @("CMakeLists.txt", "recomp_ui.cmake", "LICENSE", "README.md")) {
    Copy-Item -LiteralPath (Join-Path $root "recomp-ui\$name") -Destination (Join-Path $ui $name) -Force
}
Copy-Tree -Source (Join-Path $root "recomp-ui\assets") -Destination (Join-Path $ui "assets")
Copy-Tree -Source (Join-Path $root "recomp-ui\cmake") -Destination (Join-Path $ui "cmake")
Copy-Tree -Source (Join-Path $root "recomp-ui\src") -Destination (Join-Path $ui "src") -ExcludeDirs @("tests")

# ------------------------------------------------------- safety verification
Write-Host "Checking staged tree for ROM-derived or build output..."
$badNames = @(
    "ReccaRecomp.exe",
    "NESRecomp.exe"
)
$badPatterns = @(
    "^game_cyc.*\.c$",
    "\.nes$",
    "\.fds$",
    "\.unf$",
    "\.unif$",
    "\.sav$",
    "\.state$",
    "\.cycstate$",
    "\.pdb$",
    "\.ilk$",
    "\.obj$",
    "\.log$"
)
$badDirs = @("test-runs", "build", "build-headless", "build-window", "build-test", ".git", ".vs")
$problems = New-Object System.Collections.Generic.List[string]

foreach ($item in Get-ChildItem -LiteralPath $stage -Recurse -Force) {
    $relative = $item.FullName.Substring($stage.Length).TrimStart('\', '/')
    if ($item.PSIsContainer) {
        foreach ($dir in $badDirs) {
            if ($item.Name -eq $dir) { $problems.Add("forbidden directory: $relative") }
        }
        continue
    }
    if ($badNames -contains $item.Name) {
        $problems.Add("forbidden file: $relative")
        continue
    }
    foreach ($pattern in $badPatterns) {
        if ($item.Name -match $pattern) {
            $problems.Add("forbidden file pattern ($pattern): $relative")
            break
        }
    }
    # Reject actual cartridge/disk image signatures at the start of a file.
    if ($item.Length -ge 4 -and $item.Length -le 16MB) {
        $stream = [System.IO.File]::OpenRead($item.FullName)
        try {
            $head = New-Object byte[] 4
            $read = $stream.Read($head, 0, 4)
            if ($read -eq 4) {
                $isNes = ($head[0] -eq 0x4E -and $head[1] -eq 0x45 -and $head[2] -eq 0x53 -and $head[3] -eq 0x1A)
                $isFds = ($head[0] -eq 0x46 -and $head[1] -eq 0x44 -and $head[2] -eq 0x53 -and $head[3] -eq 0x1A)
                if ($isNes -or $isFds) { $problems.Add("ROM/disk signature: $relative") }
            }
        } finally {
            $stream.Dispose()
        }
    }
}

if ($problems.Count -gt 0) {
    $problems | ForEach-Object { Write-Host "  $_" -ForegroundColor Red }
    throw "Release staging contains forbidden content."
}

# ------------------------------------------------------------------ manifest
$sums = New-Object System.Collections.Generic.List[string]
foreach ($item in Get-ChildItem -LiteralPath $stage -Recurse -File | Sort-Object FullName) {
    $relative = $item.FullName.Substring($stage.Length).TrimStart('\', '/').Replace('\', '/')
    $hash = (Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    $sums.Add("$hash  $relative")
}
$sums | Set-Content -LiteralPath (Join-Path $stage "SHA256SUMS.txt") -Encoding ASCII

# ---------------------------------------------------------------------- ZIP
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory(
    $stage,
    $zip,
    [System.IO.Compression.CompressionLevel]::Optimal,
    $true)

$zipHash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
$zipItem = Get-Item -LiteralPath $zip
$outerSums = @(
    "# ROM-free release archive",
    "# Generated: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss K')",
    "# Size: $($zipItem.Length) bytes",
    "",
    "$zipHash  $(Split-Path -Leaf $zip)"
)
$outerSums | Set-Content -LiteralPath (Join-Path $dist "SHA256SUMS.txt") -Encoding ASCII
Write-Host ""
Write-Host "Release staged." -ForegroundColor Green
Write-Host "  Directory : $stage"
Write-Host "  Archive   : $zip"
Write-Host "  Size      : $('{0:N1}' -f ($zipItem.Length / 1MB)) MB"
Write-Host "  SHA-256   : $zipHash"
Write-Host ""
Write-Host "The archive contains no ROM, no generated game_cyc*.c, and no ReccaRecomp.exe."
