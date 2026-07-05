## Constants.gd — port de src/core/constants.gd. Unités "monde" (x,y transverses, z profondeur).
## Monde transversal FIXE 360 ; HAUTEUR adaptative portrait(480)/paysage(260) via set_world_mode.
class_name C
extends RefCounted

const HALF_W_PORTRAIT := 360
const HALF_H_PORTRAIT := 480
const HALF_H_WIDE := 260
static var HALF_W := HALF_W_PORTRAIT
static var HALF_H := HALF_H_PORTRAIT

const EDITOR_GCOLS := 6          # grille de l'éditeur : colonnes de la section (placement type Minecraft)
const EDITOR_GROWS := 8          # grille de l'éditeur : rangées de la section

const FOCAL := 600.0
const STAGE_SPAN := 14400.0      # REVENU à 14400 : 24000 espaçait trop les murs (début vide + balle qui vole) ; golden re-calé
const DRAW_DISTANCE := 3400.0
const PADDLE_W := 270.0          # largeur raquette de base (~37% du couloir à HALF_W=360)
static var PADDLE_W_SCALE := 1.0 # = HALF_W/360 (réglé par main3d) → garde ~37% sur tout écran (appliqué dans eff_hw)
const PADDLE_H := 210.0
const BALL_R := 40.0             # balle DOUBLÉE (David) — la génération (cellules multi-gate, nudge) suit ce rayon ; golden re-calé
const INITIAL_VZ := 1350.0
const MAX_VZ := 2950.0          # plafond ABAISSÉ (David « ça devient vite injouable, elle accélère trop ») — garde la marge collision
const MAX_SIDE_V := 1300.0      # relevé : la raquette peut envoyer la balle BIEN EN TRAVERS (anti-blocage)
const PAD_SIDE_MULT := 10.0     # BISEAU : pente offset→vitesse latérale (bord = renvoi sec en travers)
const PAD_LIFT := 1.6           # LIFT (ping-pong) : la vitesse de la raquette au contact s'ajoute à la balle
const PAD_SPIN := 4.2           # EFFET : spin imprimé → courbe la trajectoire en vol
const SPIN_DECAY := 0.965       # décroissance du spin par sous-pas
const SPEED_GAIN := 1.0
## Retour de proximité (levier de vitesse fidèle à l'original) : rebond proche devant = retour boosté.
const PROX_REACT := 950.0
const PROX_RETURN := 0.32        # ABAISSÉ (0.55→0.32) : les rebonds proches accélèrent BEAUCOUP moins → moins vite injouable
const BASE_DRIFT := 0.0
const FORWARD_SPEED := 500.0     # relevé (David « on sent pas la vitesse »)
const FAST_FACTOR := 2.8
const GATE_MARGIN := 120.0
const BOSS_MARGIN := 380.0
const START_LIVES := 3
const STAGE_TIME := 60.0
const POINTS_VOLLEY := 50
const POINTS_POWERUP := 150
const POINTS_BRICK := 75
const TIME_BONUS := 100
const SEGMENT_LEN := 700.0
const FIXED_DT := 1.0 / 120.0

## Palette synthwave 12 teintes (themeIndex = (stage-1) % 12).
const THEMES := [
	Vector3i(255, 25, 140), Vector3i(0, 225, 255), Vector3i(160, 45, 255), Vector3i(255, 95, 70),
	Vector3i(60, 55, 235), Vector3i(50, 255, 150), Vector3i(255, 185, 20), Vector3i(255, 30, 80),
	Vector3i(150, 255, 40), Vector3i(30, 150, 255), Vector3i(255, 120, 20), Vector3i(0, 235, 200),
]
const ACCENTS := [
	Vector3i(0, 240, 255), Vector3i(255, 45, 150), Vector3i(255, 90, 235), Vector3i(255, 215, 70),
	Vector3i(130, 130, 255), Vector3i(190, 255, 120), Vector3i(150, 60, 255), Vector3i(40, 255, 220),
	Vector3i(255, 40, 200), Vector3i(255, 150, 40), Vector3i(40, 220, 255), Vector3i(255, 70, 160),
]

## Mode monde selon orientation + ratio écran (paysage : largeur suit le ratio, clamp 1.5..2.4).
static func set_world_mode(portrait: bool, screen_ratio := 1.6) -> void:
	if portrait:
		HALF_W = HALF_W_PORTRAIT
		HALF_H = HALF_H_PORTRAIT
	else:
		HALF_H = HALF_H_WIDE
		HALF_W = int(round(HALF_H_WIDE * clampf(screen_ratio, 1.5, 2.4)))

## Budget de temps par stage (aplati : anti-idle au stage 1 + assez pour traverser un stage long).
static func stage_time_budget(stage: int) -> float:
	if stage <= 1: return 140.0
	if stage <= 3: return 135.0
	if stage <= 8: return 130.0
	return maxf(120.0, 135.0 - floor((stage - 8) / 4.0))
