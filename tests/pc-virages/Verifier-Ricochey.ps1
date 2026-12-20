# Windows PowerShell 5.1 et PowerShell 7. Aucune installation et aucune sortie audio.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Candidat,
    [Parameter(Mandatory=$true)][string]$Journaux,
    [switch]$MaterielVirages,
    [switch]$SansPresentation,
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
$dxgi = $null -ne $liste[0].PSObject.Properties['dxgi'] -and $liste[0].dxgi
if ($MaterielVirages -and !$dxgi) { throw 'Ancien candidat WARP, aucun test materiel des virages possible.' }
if ($SansPresentation -and (!$dxgi -or $null -eq $liste[0].PSObject.Properties['texture'] -or !$liste[0].texture)) { throw 'Candidat texture requis.' }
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
    if ($option -like '--essai-virages*') {
        $trace = @($lignes -match '^TRACE ')
        if ($trace.Count -ne 2018 -or !($lignes -match '^PASS 521 \+ 1497 pas') -or !($lignes -match '^PASS menu')) { throw "Cycle incomplet $nom" }
        if ((Get-FileHash (Join-Path $rep 'Pont.ppm')).Hash -ne (Get-FileHash (Join-Path $rep 'Retour.ppm')).Hash) { throw 'Retour au menu different' }
        if ($nom -ne 'clavier') {
            $ref = @(Get-Content -LiteralPath (Join-Path $sortie 'clavier/essai.log') -Encoding UTF8 | Where-Object { $_ -match '^TRACE ' })
            if (($trace -join "`n") -cne ($ref -join "`n")) { throw "Ordres ou etats differents $nom" }
        }
        if ($nom -in @('direct-warp','materiel-virages','direct-muet','capture-direct')) {
            $type = if ($nom -eq 'materiel-virages') { 'HARDWARE' } else { 'WARP' }
            if (@($lignes -match '^VIRAGES pilote=').Count -ne 1 -or
                !($lignes -match "^VIRAGES pilote=D3D_DRIVER_TYPE_$type creation=0x00000000 repli=non") -or
                !($lignes -match '^DXGI vendeur=.+ niveau=B000 refus=0 nom=.+') -or
                !($lignes -match '^DXGI premier Present=.+ sync=0 fenetre_cachee=1') -or
                !($lignes -match '^DXGI premier Present=.+ sync=1 fenetre_cachee=1')) { throw "Pilote ou presentation incorrect $nom" }
            $compte = if ($nom -eq 'capture-direct') { '8 occultes=\d+ lectures=8' } else { '1010 occultes=\d+ lectures=0' }
            if (!($lignes -match "^DXGI fin presents=$compte$") -or !($lignes -match '^DXGI fin presents=1 occultes=\d+ lectures=0$')) {
                throw "Chaine DXGI incomplete $nom"
            }
            Write-ResultatRicochey ($lignes -match '^DXGI vendeur=' | Select-Object -First 1)
            Write-ResultatRicochey ($lignes -match '^DXGI fin ' | Select-Object -First 1)
        }
        if ($nom -like 'texture-*') {
            $type = if ($nom -like 'texture-gpu*') { 'HARDWARE' } else { 'WARP' }
            $compte = if ($nom -like '*capture') { 'images=8 lectures=8' } else { 'images=1010 lectures=0' }
            if (@($lignes -match '^VIRAGES pilote=').Count -ne 1 -or
                !($lignes -match "^VIRAGES pilote=D3D_DRIVER_TYPE_$type creation=0x00000000 repli=non") -or
                !($lignes -match '^DXGI vendeur=.+ niveau=B000 refus=0 nom=.+') -or
                ($lignes -match '^DXGI (premier Present|FLIP_DISCARD)') -or
                !($lignes -match "^HORS_ECRAN $compte presents=0 fin_gpu=1$")) { throw "Texture non qualifiee $nom" }
            Write-ResultatRicochey ($lignes -match '^DXGI vendeur=' | Select-Object -First 1)
            Write-ResultatRicochey ($lignes -match '^HORS_ECRAN ' | Select-Object -First 1)
        }
        if ($nom -in @('direct-warp','materiel-virages','texture-warp','texture-gpu')) {
            $ref = @(Get-Content -LiteralPath (Join-Path $sortie 'pad/essai.log') | Where-Object { $_ -match '^PCM ' })
            if ((($lignes -match '^PCM ') -join "`n") -cne ($ref -join "`n")) { throw "PCM divergent $nom" }
        }
        if ($nom -in @('pad','direct-warp','materiel-virages','texture-warp','texture-gpu') -and (@($lignes -match '^PCM ').Count -ne 27 -or !($lignes -match '^PASS pad Y'))) { throw 'Controle PCM incomplet' }
        if ($nom -in @('muet','direct-muet','texture-gpu-muet') -and (($lignes -match '^PCM ') -or !($lignes -match '^PASS pad Confort'))) { throw 'Controle muet incomplet' }
        if ($nom -eq 'cadence' -and @($lignes -match '^CADENCE WARP ').Count -ne 1010) { throw 'Cadence incomplete' }
    }
    if ($nom -eq 'direct3d' -or $nom -eq 'warp') {
        if (!($lignes -match 'resultat OK')) { throw 'Rendu incomplet' }
        if ($null -ne $liste[0].PSObject.Properties['sondeClassique']) {
            $demande = if ($nom -eq 'warp') { 'WARP' } else { 'HARDWARE' }
            $mode = @($lignes -match '^CLASSIQUE ')
            $ids = @($lignes -match '^DXGI vendeur=')
            if ($mode.Count -ne 1 -or $ids.Count -ne 1 -or
                $mode[0] -notmatch "^CLASSIQUE demande=$demande pilote=D3D_DRIVER_TYPE_(HARDWARE|WARP) repli=(oui|non) admissible_materiel=([01])$") {
                throw "Diagnostic classique incomplet $nom"
            }
            $pilote = $Matches[1]
            $repli = $Matches[2]
            $admissible = [int]$Matches[3]
            if ($ids[0] -notmatch '^DXGI vendeur=([0-9A-F]+) modele=([0-9A-F]+) flags=([0-9A-F]+) luid=[0-9A-F]{8}:[0-9A-F]{8} niveau=B000 refus=([01]) nom=.+') {
                throw 'Identifiants DXGI incomplets'
            }
            $logiciel = (($Matches[1] -eq '1414' -and $Matches[2] -eq '008C') -or (([Convert]::ToUInt32($Matches[3],16) -band 3) -ne 0))
            $refus = [int]$Matches[4]
            if (($demande -eq 'WARP' -and $pilote -ne 'WARP') -or
                (($repli -eq 'oui') -ne ($demande -ne $pilote)) -or
                ($refus -ne [int]($pilote -eq 'HARDWARE' -and $logiciel)) -or
                ($admissible -ne [int]($pilote -eq 'HARDWARE' -and !$logiciel))) {
                throw 'Classification classique incoherente'
            }
            Write-ResultatRicochey $mode[0]
            Write-ResultatRicochey $ids[0]
        } else {
            Write-ResultatRicochey ('Classique uniquement, adaptateur non certifie | ' + ($lignes | Select-Object -First 1))
        }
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
if ($SansPresentation -or ($EtenduCI -and $null -ne $liste[0].PSObject.Properties['texture'])) {
    Write-ResultatRicochey 'Textures D3D11 hors ecran. Aucune mesure de presentation.'
    Invoke-RecetteRicochey 'texture-warp' '--essai-virages --virages-texture' @('PAD_SON')
    Invoke-RecetteRicochey 'texture-warp-capture' '--essai-virages --virages-texture --capture-virages'
    if ($SansPresentation -and $MaterielVirages) {
        Invoke-RecetteRicochey 'texture-gpu' '--essai-virages --virages-texture --virages-gpu' @('PAD_SON')
        Invoke-RecetteRicochey 'texture-gpu-muet' '--essai-virages --virages-texture --virages-gpu' @('PAD_SON','PAD_MUET')
        Invoke-RecetteRicochey 'texture-gpu-capture' '--essai-virages --virages-texture --virages-gpu --capture-virages'
    }
}
if ($dxgi -and !$SansPresentation) {
    Invoke-RecetteRicochey 'direct-warp' '--essai-virages --virages-warp-direct' @('PAD_SON')
    Invoke-RecetteRicochey 'direct-muet' '--essai-virages --virages-warp-direct' @('PAD_SON','PAD_MUET')
    if ($EtenduCI) {
        Invoke-RecetteRicochey 'capture-ref' '--essai-virages --capture-virages'
        Invoke-RecetteRicochey 'capture-direct' '--essai-virages --virages-warp-direct --capture-virages'
        $images = @(Get-ChildItem -LiteralPath (Join-Path $sortie 'capture-ref') -Filter '*.rgb')
        if ($images.Count -ne 8) { throw 'Captures manquantes' }
        foreach ($image in $images) {
            $autre = Join-Path (Join-Path $sortie 'capture-direct') $image.Name
            if ($null -ne $liste[0].PSObject.Properties['texture']) {
                $texture = Join-Path (Join-Path $sortie 'texture-warp-capture') $image.Name
                if ((Get-FileHash $image.FullName).Hash -ne (Get-FileHash $texture).Hash) { throw "Texture differente $texture" }
            }
            if ($image.Length -ne 794880 -or (Get-FileHash $image.FullName).Hash -ne (Get-FileHash $autre).Hash) { throw "Pixels differents $autre" }
        }
        Write-ResultatRicochey 'OK 8 captures RGB WARP identiques avant habillage'
    }
    if ($MaterielVirages) {
        Invoke-RecetteRicochey 'materiel-virages' '--essai-virages --virages-gpu' @('PAD_SON')
    } else { Write-ResultatRicochey 'Virages WARP logiciel. Materiel non demande.' }
}
if ($EtenduCI) {
    Invoke-RecetteRicochey 'accueil' '--essai-accueil'
    Invoke-RecetteRicochey 'cockpit' '--essai-cockpit --warp'
    Invoke-RecetteRicochey 'demo' '--essai-demo --warp'
    Invoke-RecetteRicochey 'manette' '--essai-manette --warp'
}
Write-ResultatRicochey 'PASS hors ecran. Aucun controle humain ou peripherique physique certifie.'
