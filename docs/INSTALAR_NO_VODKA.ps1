# Instalador automatico do Leonida Nemesis v1.1 by LucVoid para VODKA / ViceHook
$ErrorActionPreference = "Stop"

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$candidateSources = @(
    (Join-Path $scriptDir "mods"),
    $scriptDir,
    (Join-Path (Split-Path -Parent $scriptDir) "output\stage_v1.1"),
    (Join-Path (Split-Path -Parent $scriptDir) "output\stage_v1.0")
)

$pkgDir = $null
foreach ($cand in $candidateSources) {
    if ((Test-Path (Join-Path $cand "nemesis_mod.asi")) -and (Test-Path (Join-Path $cand "nemesis_core.dll"))) {
        $pkgDir = $cand
        break
    }
}

if (-not $pkgDir) {
    Write-Host "ERRO: Binarios 'nemesis_mod.asi' e 'nemesis_core.dll' nao encontrados ao lado deste script." -ForegroundColor Red
    Read-Host "Pressione Enter para sair"
    exit 1
}

Write-Host "=== Instalador Leonida Nemesis v1.1 by LucVoid (GTA VI + VODKA + ViceHook) ===" -ForegroundColor Cyan
Write-Host "Origem detectada: $pkgDir" -ForegroundColor DarkGray
$defaultMods = Read-Host "Cole o caminho da sua pasta 'mods' do VODKA (ex: C:\Games\GTA6...\vodka-win64\mods)"

if ([string]::IsNullOrWhiteSpace($defaultMods)) {
    Write-Host "Instalacao cancelada." -ForegroundColor Yellow
    exit 0
}

$targetMods = $defaultMods.Trim('"').Trim()
if (-not (Test-Path $targetMods)) {
    New-Item -ItemType Directory -Path $targetMods -Force | Out-Null
}

$coreFiles = @("nemesis_core.dll", "nemesis_mod.asi", "nemesis_config.ini")
foreach ($f in $coreFiles) {
    $src = Join-Path $pkgDir $f
    if (Test-Path $src) {
        Copy-Item $src (Join-Path $targetMods $f) -Force
        Write-Host "Copiado: $f -> $targetMods" -ForegroundColor Green
    } else {
        Write-Host "AVISO: $f nao encontrado em $pkgDir" -ForegroundColor Yellow
    }
}

foreach ($opt in @("ViceHook.dll", "ViceMenu.asi")) {
    $srcOpt = Join-Path $pkgDir $opt
    if (Test-Path $srcOpt) {
        Copy-Item $srcOpt (Join-Path $targetMods $opt) -Force
        Write-Host "Copiado (opcional): $opt -> $targetMods" -ForegroundColor Green
    }
}

Write-Host ""
Write-Host "Pronto! Certifique-se de que o ViceHook esteja ativo na pasta 'mods' e aperte F8 (ou LB + D-Pad Baixo no controle) dentro do jogo." -ForegroundColor Cyan
Read-Host "Pressione Enter para fechar"
