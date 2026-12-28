param(
    [string]$Version = "1.0.0-rc.1",
    [string]$ObsRoot = "D:\dev\DurianStreamingStudio",
    [string]$EngineRoot = "d:\OneDrive\Proyectos\Cyber Haute Couture\twitch_overlay"
)

$ErrorActionPreference = "Stop"

$ReleaseBase = Join-Path $ObsRoot "release"
$StageName   = "DurianStreamingStudio-$Version-win64"
$StageDir    = Join-Path $ReleaseBase $StageName
$ZipPath     = Join-Path $ReleaseBase "$StageName-portable.zip"
$Rundir      = Join-Path $ObsRoot "build_x64\rundir\RelWithDebInfo"

Write-Host "=== Packaging Durian Streaming Studio v$Version (Windows x64 Portable - No Installer) ===" -ForegroundColor Cyan

if (Test-Path $StageDir) { Remove-Item -Recurse -Force $StageDir }
if (Test-Path $ZipPath)  { Remove-Item -Force $ZipPath }
New-Item -ItemType Directory -Path $StageDir -Force | Out-Null

# 1. Copy OBS + durian-bridge runtime (excluding debug symbols .pdb/.lib/.exp)
Write-Host "[1/7] Copying native OBS + durian-bridge runtime..." -ForegroundColor Yellow
robocopy $Rundir $StageDir /E /NFL /NDL /NJH /NJS /XF *.pdb *.lib *.exp *.ilk | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy rundir failed with code $LASTEXITCODE" }

# Ensure Durian Obsidian theme is present in data/obs-studio/themes/
$ThemeSrc = Join-Path $ObsRoot "frontend\data\themes\Yami_DurianObsidian.ovt"
$ThemeDst = Join-Path $StageDir "data\obs-studio\themes"
New-Item -ItemType Directory -Path $ThemeDst -Force | Out-Null
Copy-Item $ThemeSrc $ThemeDst -Force

# Verify Qt6 Multimedia & TLS Schannel plugins are present in portable bin/64bit
$RequiredDlls = @(
    "bin\64bit\Qt6Multimedia.dll",
    "bin\64bit\multimedia\windowsmediaplugin.dll",
    "bin\64bit\tls\qschannelbackend.dll",
    "bin\64bit\tls\qcertonlybackend.dll",
    "core\durian-bridge\durian-bridge.dll"
)
foreach ($rel in $RequiredDlls) {
    $full = Join-Path $StageDir $rel
    if (-not (Test-Path $full)) { throw "Missing required runtime binary: $rel" }
}

# 2. Bundle portable Node.js runtime
Write-Host "[2/7] Bundling portable Node.js runtime..." -ForegroundColor Yellow
$NodeExe = (Get-Command node).Source
$RuntimeDir = Join-Path $StageDir "durian-engine\runtime"
New-Item -ItemType Directory -Path $RuntimeDir -Force | Out-Null
Copy-Item $NodeExe (Join-Path $RuntimeDir "node.exe") -Force

# 3. Copy durian-engine compiled packages (shared, backend, frontend/dist) - excluding any .env or .db secrets
Write-Host "[3/7] Copying durian-engine (shared, backend, frontend + 131 overlays)..." -ForegroundColor Yellow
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
robocopy (Join-Path $EngineRoot "packages\backend\dist") (Join-Path $BackendDst "dist") /E /NFL /NDL /NJH /NJS /XF .env *.env *.db *.db-wal *.db-shm | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy backend/dist failed" }
if (Test-Path (Join-Path $EngineRoot "packages\backend\prisma")) {
    robocopy (Join-Path $EngineRoot "packages\backend\prisma") (Join-Path $BackendDst "prisma") /E /NFL /NDL /NJH /NJS /XF *.db *.db-wal *.db-shm | Out-Null
}

# frontend dist (includes +130 overlays in dist/overlays/)
$FrontendDistDst = Join-Path $EngineStage "packages\frontend\dist"
New-Item -ItemType Directory -Path $FrontendDistDst -Force | Out-Null
robocopy (Join-Path $EngineRoot "packages\frontend\dist") $FrontendDistDst /E /NFL /NDL /NJH /NJS | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy frontend/dist failed" }

# 4. Apply security hardening & overlay connector patches to staged durian-engine
Write-Host "[4/7] Applying release security hardening & overlay patches..." -ForegroundColor Yellow

# 4a. Bind backend strictly to 127.0.0.1 (never expose to LAN 0.0.0.0)
$BackendIndex = Join-Path $BackendDst "dist\index.js"
if (Test-Path $BackendIndex) {
    $txt = Get-Content $BackendIndex -Raw -Encoding UTF8
    $txt = $txt -replace "host:\s*'0\.0\.0\.0'", "host: '127.0.0.1'"
    Set-Content -Path $BackendIndex -Value $txt -Encoding UTF8 -NoNewline
}

# 4b. Never log LOCAL_API_TOKEN in plaintext
$BackendConfig = Join-Path $BackendDst "dist\config.js"
if (Test-Path $BackendConfig) {
    $txt = Get-Content $BackendConfig -Raw -Encoding UTF8
    $txt = $txt -replace "console\.log\(`\[config\] LOCAL_API_TOKEN auto-generated: \$\{process\.env\.LOCAL_API_TOKEN\}`\);", "console.log('[config] LOCAL_API_TOKEN initialized.');"
    Set-Content -Path $BackendConfig -Value $txt -Encoding UTF8 -NoNewline
}

# 4c. Patch alerta_cyberpunk.html to connect to live Twitch & YouTube Socket.IO events if missing
$CyberAlert = Join-Path $FrontendDistDst "overlays\alerta_cyberpunk.html"
if (Test-Path $CyberAlert) {
    $txt = Get-Content $CyberAlert -Raw -Encoding UTF8
    if ($txt -notmatch "socket\.io") {
        $socketSnippet = @"

        // -- Live Twitch & YouTube Socket.IO connector --
        (function initDurianSocket() {
            const params = new URLSearchParams(window.location.search);
            const CHANNEL = (params.get('channel') || '').trim().toLowerCase();
            const BACKEND_URL = params.get('backend') || window.location.origin;
            function loadSock(cb) {
                if (typeof io !== 'undefined') return cb();
                const s = document.createElement('script');
                s.src = './js/socket.io.js';
                s.onload = cb;
                s.onerror = () => setTimeout(() => loadSock(cb), 2500);
                document.head.appendChild(s);
            }
            loadSock(() => {
                const socket = io(BACKEND_URL, { transports: ['websocket'] });
                socket.on('connect', () => { if (CHANNEL) socket.emit('join:channel', CHANNEL); });
                const push = (type, username, amount) => {
                    queue.push({ action: 'NEW_ALERT', type, username: username || 'Viewer', amount: amount || '' });
                    processQueue();
                };
                socket.on('channel:follow', (p) => push('FOLLOWER', p.userDisplayName));
                socket.on('channel:subscribe', (p) => push('SUBSCRIBER', p.userDisplayName, p.isGift ? 'GIFT SUB' : (p.platform === 'youtube' ? 'MEMBER' : 'SUB')));
                socket.on('channel:subscription-message', (p) => push('SUBSCRIBER', p.userDisplayName, (p.cumulativeMonths || 1) + ' MESES'));
                socket.on('channel:subgift', (p) => push('SUBSCRIBER', p.gifterDisplayName, (p.amount || 1) + ' GIFT SUBS'));
                socket.on('channel:cheer', (p) => push(p.platform === 'youtube' ? 'DONATION' : 'BITS', p.userDisplayName, p.formattedAmount || ((p.bits || 0) + ' BITS')));
                socket.on('channel:raid', (p) => push('RAID', p.fromDisplayName, (p.viewerCount || 0) + ' VIEWERS'));
            });
        })();
    </script>
"@
        $txt = $txt -replace "\s*</script>", $socketSnippet
        Set-Content -Path $CyberAlert -Value $txt -Encoding UTF8 -NoNewline
    }
}

# 5. Copy backend runtime node_modules (excluding heavy frontend/electron/build dev packages)
Write-Host "[5/7] Copying backend runtime dependencies (pruned)..." -ForegroundColor Yellow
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

# 6. Enable TRUE OBS Portable Mode + Add launcher script, GPL license and README
Write-Host "[6/7] Configuring isolated Portable Mode, launcher, COPYING and README..." -ForegroundColor Yellow
# portable_mode.txt guarantees OBS never overwrites %APPDATA%\obs-studio of existing OBS installs!
Set-Content -Path (Join-Path $StageDir "portable_mode.txt") -Value "" -Encoding ASCII

Copy-Item (Join-Path $ObsRoot "COPYING") $StageDir -Force
Copy-Item (Join-Path $ObsRoot "README.md") $StageDir -Force
Copy-Item (Join-Path $ObsRoot "DURIAN_PATCHES.md") $StageDir -Force

$Launcher = @"
@echo off
title Durian Streaming Studio v$Version (Portable)
cd /d "%~dp0bin\64bit"
start "" "%~dp0bin\64bit\obs64.exe" --portable %*
"@
Set-Content -Path (Join-Path $StageDir "DurianStreamingStudio.bat") -Value $Launcher -Encoding ASCII

# 7. Compress to portable ZIP using .NET ZipFile (fast, reliable)
Write-Host "[7/7] Compressing to $ZipPath ..." -ForegroundColor Yellow
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($StageDir, $ZipPath, [System.IO.Compression.CompressionLevel]::Optimal, $true)

$SizeMB = [math]::Round((Get-Item $ZipPath).Length / 1MB, 2)
$Hash   = (Get-FileHash $ZipPath -Algorithm SHA256).Hash

Write-Host ""
Write-Host "=== SUCCESS ===" -ForegroundColor Green
Write-Host "Package: $ZipPath"
Write-Host "Size:    $SizeMB MB"
Write-Host "SHA256:  $Hash"
