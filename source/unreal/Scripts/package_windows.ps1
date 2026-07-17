param(
    [string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.8",
    [string]$ArchiveDir = ""
)

$ErrorActionPreference = "Stop"
$ProjectDir = Split-Path -Parent $PSScriptRoot
$RepoDir = Split-Path -Parent (Split-Path -Parent $ProjectDir)
if ([string]::IsNullOrWhiteSpace($ArchiveDir)) {
    $ArchiveDir = Join-Path $RepoDir "out\unreal\windows"
}

$Uat = Join-Path $EngineRoot "Engine\Build\BatchFiles\RunUAT.bat"
if (-not (Test-Path $Uat)) {
    throw "RunUAT.bat introuvable: $Uat"
}

& $Uat BuildCookRun `
    "-project=$ProjectDir\Ricochey.uproject" `
    -target=Ricochey `
    -noP4 `
    -platform=Win64 `
    -clientconfig=Shipping `
    -build `
    -cook `
    -stage `
    -pak `
    -iostore `
    -archive `
    "-archivedirectory=$ArchiveDir" `
    -utf8output

if ($LASTEXITCODE -ne 0) {
    throw "BuildCookRun Windows a echoue avec le code $LASTEXITCODE"
}

$Executable = Get-ChildItem -Path $ArchiveDir -Filter "Ricochey.exe" -Recurse | Select-Object -First 1
if ($null -eq $Executable) {
    throw "Ricochey.exe absent de l'archive $ArchiveDir"
}
Write-Host "Archive Windows prete: $($Executable.DirectoryName)"
