## InputState — port de src/core/input.ts. Contrat d'entrée : la sim ne connaît ni souris ni tactile.
## Les adaptateurs plateforme remplissent cette structure ; le core lit puis remet à false les fronts.
class_name InputState
extends RefCounted

var paddleX := 0.0
var paddleY := 0.0
var advance := false       # marche avant maintenue
var advanceFast := false   # marche rapide
var throttle := 0.0        # variateur analogique : 0=arrêt, 1=normal, ~2=boost
var launch := false        # front montant : lancer la balle
var restart := false       # front montant : rejouer
var muteToggle := false    # front montant : mute
var pauseToggle := false   # front montant : pause
var quit := false          # front montant : abandon
var menuStart := 0         # titre : 0=rien, 1=1 joueur, 2=2 joueurs
