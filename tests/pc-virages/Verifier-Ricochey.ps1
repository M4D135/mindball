# Windows PowerShell 5.1 et PowerShell 7. Aucune installation et aucune sortie audio.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Candidat,
    [Parameter(Mandatory=$true)][string]$Journaux,
    [switch]$EtenduCI
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if ($EtenduCI -and $env:GITHUB_ACTIONS -ne 'true') { throw 'Tests complementaires reserves a la CI.' }
$base = (Get-Item -LiteralPath $Candidat).FullName
$exe = Join-Path $base 'Ricochey.exe'
if (Test-Path -LiteralPath $Journaux) { throw 'Choisir un dossier de journaux neuf.' }
function Test-ReposRicochey {
    if (Get-Process -Name Ricochey -ErrorAction SilentlyContinue) { throw 'Ricochey deja en cours. Essais suspendus.' }
}
Test-ReposRicochey
$liste = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'candidat.json') -Raw | ConvertFrom-Json
if ($liste.Count -ne 56 -or @(Get-ChildItem -LiteralPath $base -File -Force -Recurse).Count -ne 56) { throw 'Contenu du candidat inattendu.' }
foreach ($item in $liste) {
    $chemin = Join-Path $base $item.fichier
    if ((Get-FileHash -LiteralPath $chemin -Algorithm SHA256).Hash -ne $item.sha256) { throw "Empreinte incorrecte $chemin" }
}
$sortie = (New-Item -ItemType Directory -Path $Journaux).FullName
$rapport = Join-Path $sortie 'bilan.txt'
function Write-ResultatRicochey([string]$ligne) {
    Add-Content -LiteralPath $rapport -Value $ligne -Encoding UTF8
    Write-Output $ligne
}
Write-ResultatRicochey ("{0} | Windows {1} | 56 empreintes SHA-256 OK" -f (Get-Date -Format o),[Environment]::OSVersion.Version)
function Invoke-RecetteRicochey([string]$nom,[string]$option,[string[]]$modes=@()) {
    Test-ReposRicochey
    $rep = (New-Item -ItemType Directory -Path (Join-Path $sortie $nom)).FullName
    $log = Join-Path $rep 'essai.log'
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = $exe
    $info.WorkingDirectory = $rep
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.WindowStyle = [System.Diagnostics.ProcessWindowStyle]::Hidden
    $info.Arguments = $option + ' --journal "' + $log + '"'
    foreach ($cle in @($info.EnvironmentVariables.Keys)) {
        if ($cle -like 'RICOCHEY_*') { $info.EnvironmentVariables.Remove($cle) }
    }
    foreach ($mode in $modes) { $info.EnvironmentVariables["RICOCHEY_QA_$mode"] = '1' }
    $prog = [System.Diagnostics.Process]::Start($info)
    try {
        $max = [datetime]::UtcNow.AddSeconds(180)
        while (!$prog.WaitForExit(500)) {
            $autre = Get-Process -Name Ricochey -ErrorAction SilentlyContinue | Where-Object { $_.Id -ne $prog.Id }
            if ($autre -or [datetime]::UtcNow -gt $max) {
                if (!$prog.HasExited) { $prog.Kill(); $prog.WaitForExit() }
                throw "Arret du seul essai $nom (partie ou delai)."
            }
        }
        if ($prog.ExitCode -ne 0) { throw "Echec $nom code $($prog.ExitCode)" }
    } finally { $prog.Dispose() }
    $lignes = Get-Content -LiteralPath $log -Encoding UTF8
    if (!$lignes -or ($lignes -match 'ECHEC')) { throw "Journal invalide $nom" }
    if ($option -eq '--essai-virages') {
        $trace = @($lignes -match '^TRACE ')
        if ($trace.Count -ne 2018 -or !($lignes -match '^PASS 521 \+ 1497 pas') -or !($lignes -match '^PASS menu')) { throw "Cycle incomplet $nom" }
        if ((Get-FileHash (Join-Path $rep 'Pont.ppm')).Hash -ne (Get-FileHash (Join-Path $rep 'Retour.ppm')).Hash) { throw 'Retour au menu different' }
        if ($nom -ne 'clavier') {
            $ref = @(Get-Content -LiteralPath (Join-Path $sortie 'clavier/essai.log') -Encoding UTF8 | Where-Object { $_ -match '^TRACE ' })
            if (($trace -join "`n") -cne ($ref -join "`n")) { throw "Ordres ou etats differents $nom" }
        }
        if ($nom -eq 'pad' -and (@($lignes -match '^PCM ').Count -ne 27 -or !($lignes -match '^PASS pad Y'))) { throw 'Controle PCM incomplet' }
        if ($nom -eq 'muet' -and (($lignes -match '^PCM ') -or !($lignes -match '^PASS pad Confort'))) { throw 'Controle muet incomplet' }
        if ($nom -eq 'cadence' -and @($lignes -match '^CADENCE WARP ').Count -ne 1010) { throw 'Cadence incomplete' }
    }
    if ($nom -eq 'direct3d' -or $nom -eq 'warp') {
        if (!($lignes -match 'resultat OK')) { throw 'Rendu incomplet' }
        Write-ResultatRicochey ($lignes | Select-Object -First 1)
    }
    Write-ResultatRicochey "OK $nom"
}
Invoke-RecetteRicochey 'direct3d' '--essai'
Invoke-RecetteRicochey 'warp' '--essai --warp'
Invoke-RecetteRicochey 'reprise' '--essai-reprise'
Invoke-RecetteRicochey 'clavier' '--essai-virages'
Invoke-RecetteRicochey 'pad' '--essai-virages' @('PAD_SON')
Invoke-RecetteRicochey 'muet' '--essai-virages' @('PAD_SON','PAD_MUET')
Invoke-RecetteRicochey 'cadence' '--essai-virages' @('CADENCE')
if ($EtenduCI) {
    Invoke-RecetteRicochey 'accueil' '--essai-accueil'
    Invoke-RecetteRicochey 'cockpit' '--essai-cockpit --warp'
    Invoke-RecetteRicochey 'demo' '--essai-demo --warp'
    Invoke-RecetteRicochey 'manette' '--essai-manette --warp'
}
Write-ResultatRicochey 'PASS hors ecran. Aucun controle humain ou peripherique physique certifie.'
