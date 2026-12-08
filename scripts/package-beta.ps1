param(
    [string]$Version = "0.9.0-beta.1",
    [string]$ObsRoot = "D:\dev\DurianStreamingStudio",
    [string]$EngineRoot = "d:\OneDrive\Proyectos\Cyber Haute Couture\twitch_overlay"
)

$ErrorActionPreference = "Stop"

$ReleaseBase = Join-Path $ObsRoot "release"
$StageName   = "DurianStreamingStudio-$Version-win64"
$StageDir    = Join-Path $ReleaseBase $StageName
$ZipPath     = Join-Path $ReleaseBase "$StageName-portable.zip"
$Rundir      = Join-Path $ObsRoot "build_x64\rundir\RelWithDebInfo"

Write-Host "=== Packaging Durian Streaming Studio v$Version (Windows x64 Portable Beta) ===" -ForegroundColor Cyan

if (Test-Path $StageDir) { Remove-Item -Recurse -Force $StageDir }
if (Test-Path $ZipPath)  { Remove-Item -Force $ZipPath }
New-Item -ItemType Directory -Path $StageDir -Force | Out-Null

# 1. Copy OBS + durian-bridge runtime (excluding debug symbols .pdb/.lib/.exp)
Write-Host "[1/6] Copying native OBS + durian-bridge runtime..." -ForegroundColor Yellow
robocopy $Rundir $StageDir /E /NFL /NDL /NJH /NJS /XF *.pdb *.lib *.exp *.ilk | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy rundir failed with code $LASTEXITCODE" }

# Ensure Durian Obsidian theme is present in data/obs-studio/themes/
$ThemeSrc = Join-Path $ObsRoot "frontend\data\themes\Yami_DurianObsidian.ovt"
$ThemeDst = Join-Path $StageDir "data\obs-studio\themes"
New-Item -ItemType Directory -Path $ThemeDst -Force | Out-Null
Copy-Item $ThemeSrc $ThemeDst -Force

# 2. Bundle portable Node.js runtime
Write-Host "[2/6] Bundling portable Node.js runtime..." -ForegroundColor Yellow
$NodeExe = (Get-Command node).Source
$RuntimeDir = Join-Path $StageDir "durian-engine\runtime"
New-Item -ItemType Directory -Path $RuntimeDir -Force | Out-Null
Copy-Item $NodeExe (Join-Path $RuntimeDir "node.exe") -Force

# 3. Copy durian-engine compiled packages (shared, backend, frontend/dist)
Write-Host "[3/6] Copying durian-engine (shared, backend, frontend + 57 overlays)..." -ForegroundColor Yellow
$EngineStage = Join-Path $StageDir "durian-engine"
Copy-Item (Join-Path $EngineRoot "package.json") $EngineStage -Force

# shared
$SharedDst = Join-Path $EngineStage "packages\shared"
New-Item -ItemType Directory -Path $SharedDst -Force | Out-Null
Copy-Item (Join-Path $EngineRoot "packages\shared\package.json") $SharedDst -Force
robocopy (Join-Path $EngineRoot "packages\shared\dist") (Join-Path $SharedDst "dist") /E /NFL /NDL /NJH /NJS | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy shared/dist failed" }

# backend
$BackendDst = Join-Path $EngineStage "packages\backend"
New-Item -ItemType Directory -Path $BackendDst -Force | Out-Null
Copy-Item (Join-Path $EngineRoot "packages\backend\package.json") $BackendDst -Force
robocopy (Join-Path $EngineRoot "packages\backend\dist") (Join-Path $BackendDst "dist") /E /NFL /NDL /NJH /NJS | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy backend/dist failed" }
if (Test-Path (Join-Path $EngineRoot "packages\backend\prisma")) {
    robocopy (Join-Path $EngineRoot "packages\backend\prisma") (Join-Path $BackendDst "prisma") /E /NFL /NDL /NJH /NJS /XF *.db *.db-wal *.db-shm | Out-Null
}

# frontend dist (includes +57 overlays in dist/overlays/)
$FrontendDistDst = Join-Path $EngineStage "packages\frontend\dist"
New-Item -ItemType Directory -Path $FrontendDistDst -Force | Out-Null
robocopy (Join-Path $EngineRoot "packages\frontend\dist") $FrontendDistDst /E /NFL /NDL /NJH /NJS | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy frontend/dist failed" }

# 4. Copy backend runtime node_modules (excluding heavy frontend/electron/build dev packages)
Write-Host "[4/6] Copying backend runtime dependencies (pruned)..." -ForegroundColor Yellow
$ExcludeDirs = @(
    "@streamdaemon", "prisma", ".ignored",
    "electron", "electron-builder", "app-builder-bin", "7zip-bin", "dmg-builder",
    "typescript", "vite", "@vitejs", "rollup", "@rollup", "esbuild", "@esbuild",
    "eslint", "@eslint", "@typescript-eslint", "prettier", "vitest", "@vitest",
    "playwright", "playwright-core", "@playwright", "jsdom", "gsap",
    "react", "react-dom", "recharts", "pixi.js", "framer-motion", "matter-js",
    "@tanstack", "lucide-react", "three", "@types", "@babel", "postcss", "autoprefixer",
    "tailwindcss", "concurrently", "tsx", "nodemon", "jest", "@jest", ".cache"
)
$NodeModulesDst = Join-Path $EngineStage "node_modules"
robocopy (Join-Path $EngineRoot "node_modules") $NodeModulesDst /E /XJ /NFL /NDL /NJH /NJS /XD $ExcludeDirs /XF *.map *.ts *.d.ts | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy node_modules failed with code $LASTEXITCODE" }

# Recreate @streamdaemon/shared workspace link as real folder so Node ESM resolves it cleanly
$ScopeDir = Join-Path $NodeModulesDst "@streamdaemon"
New-Item -ItemType Directory -Path $ScopeDir -Force | Out-Null
$SharedLink = Join-Path $ScopeDir "shared"
if (Test-Path $SharedLink) { Remove-Item -Recurse -Force $SharedLink }
robocopy $SharedDst $SharedLink /E /NFL /NDL /NJH /NJS | Out-Null

# 5. Add launcher script, GPL license and README
Write-Host "[5/6] Adding launcher, COPYING (GPLv2+) and README..." -ForegroundColor Yellow
Copy-Item (Join-Path $ObsRoot "COPYING") $StageDir -Force
Copy-Item (Join-Path $ObsRoot "README.md") $StageDir -Force
Copy-Item (Join-Path $ObsRoot "DURIAN_PATCHES.md") $StageDir -Force

$Launcher = @"
@echo off
title Durian Streaming Studio v$Version
cd /d "%~dp0bin\64bit"
start "" "%~dp0bin\64bit\obs64.exe" %*
"@
Set-Content -Path (Join-Path $StageDir "DurianStreamingStudio.bat") -Value $Launcher -Encoding ASCII

# 6. Compress to portable ZIP using .NET ZipFile (fast, reliable)
Write-Host "[6/6] Compressing to $ZipPath ..." -ForegroundColor Yellow
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($StageDir, $ZipPath, [System.IO.Compression.CompressionLevel]::Optimal, $true)

$SizeMB = [math]::Round((Get-Item $ZipPath).Length / 1MB, 2)
$Hash   = (Get-FileHash $ZipPath -Algorithm SHA256).Hash

Write-Host ""
Write-Host "=== SUCCESS ===" -ForegroundColor Green
Write-Host "Package: $ZipPath"
Write-Host "Size:    $SizeMB MB"
Write-Host "SHA256:  $Hash"
