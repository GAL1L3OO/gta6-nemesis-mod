# Instalador automatico do Nemesis System Mod v0.5 by LucVoid + ViceHook para VODKA
$ErrorActionPreference = "Stop"

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$pkgMods = Join-Path $scriptDir "mods"

if (-not (Test-Path $pkgMods)) {
    Write-Host "ERRO: Pasta 'mods' nao encontrada ao lado deste script." -ForegroundColor Red
    Read-Host "Pressione Enter para sair"
    exit 1
}

Write-Host "=== Instalador Nemesis System Mod v0.5 by LucVoid (GTA VI + VODKA + ViceHook) ===" -ForegroundColor Cyan
$defaultMods = Read-Host "Cole o caminho da sua pasta 'mods' do VODKA (ex: C:\Games\GTA6...\vodka-win64\mods)"

if ([string]::IsNullOrWhiteSpace($defaultMods)) {
    Write-Host "Instalacao cancelada." -ForegroundColor Yellow
    exit 0
}

$targetMods = $defaultMods.Trim('"').Trim()
if (-not (Test-Path $targetMods)) {
    New-Item -ItemType Directory -Path $targetMods -Force | Out-Null
}

$files = @("ViceHook.dll", "ViceMenu.asi", "nemesis_core.dll", "nemesis_mod.asi")
foreach ($f in $files) {
    $src = Join-Path $pkgMods $f
    if (-not (Test-Path $src)) {
        Write-Host "AVISO: $f nao encontrado no pacote." -ForegroundColor Yellow
        continue
    }
    Copy-Item $src (Join-Path $targetMods $f) -Force
    Write-Host "Copiado: $f -> $targetMods" -ForegroundColor Green
}

Write-Host ""
Write-Host "Pronto! Agora abra o VODKA -> Mods -> Atualizar, ative ViceHook.dll, ViceMenu.asi e nemesis_mod.asi, e aperte F8 no jogo." -ForegroundColor Cyan
Read-Host "Pressione Enter para fechar"
