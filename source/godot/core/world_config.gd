## WorldConfig.gd — Dimensions physiques FIGÉES du tunnel pour une run.
##
## Découple le CŒUR (collisions, génération, taille raquette) des globaux C.HALF_W/H, qui ne sont
## plus qu'un état du RENDU (caméra/projection pilotées par l'aspect écran). Une run = un WorldConfig
## immuable : la géométrie gameplay est IDENTIQUE sur tout appareil (même seed → même couloir → mêmes
## collisions), indépendamment de l'orientation ou du ratio écran. Le rendu adapte uniquement sa caméra.
##
## Valeurs CANONIQUES = portrait (360×480). Le golden level_ref.json et les garde-fous partent de là :
## on ne change JAMAIS ces dimensions dans le cœur à runtime.
class_name WorldConfig
extends RefCounted

const C := preload("res://core/constants.gd")

var HALF_W: float
var HALF_H: float
## Demi-largeur de raquette de BASE (collision), fraction FIXE du couloir (= PADDLE_W/2 sur monde 360).
## Indépendante de l'aspect écran → taille gameplay reproductible. (levelScale s'applique en plus.)
var paddle_half_w_base: float
var paddle_half_h_base: float

func _init(half_w: float = C.HALF_W_PORTRAIT, half_h: float = C.HALF_H_PORTRAIT) -> void:
	HALF_W = half_w
	HALF_H = half_h
	# Base = PADDLE_W/H bruts (sur monde portrait, C.PADDLE_W_SCALE valait 1.0 → comportement inchangé).
	paddle_half_w_base = C.PADDLE_W / 2.0
	paddle_half_h_base = C.PADDLE_H / 2.0

## Dictionnaire dims pour les appels Level.gen_chunk/gen_multi/gen_enemy (qui attendent {HALF_W,HALF_H}).
func dims() -> Dictionary:
	return {"HALF_W": HALF_W, "HALF_H": HALF_H}

## Limite transverse de la bille (centre à un rayon des parois), utile pour les rebonds/prédictions.
func paddle_lim_x() -> float:
	return HALF_W - C.BALL_R
func paddle_lim_y() -> float:
	return HALF_H - C.BALL_R

## WorldConfig portrait canonique (helper explicite pour les tests / start_game).
static func portrait() -> WorldConfig:
	return WorldConfig.new(C.HALF_W_PORTRAIT, C.HALF_H_PORTRAIT)
