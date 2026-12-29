#include "RicocheyGamepadControls.h"
struct Direction { double x, y; };
static Direction brut(const FVector2D& v) { return {v.X,v.Y}; }
static FVector2D vecteur(Direction v) { return {v.x,v.y}; }
extern "C" Direction ricochey_stick_courbe(Direction);
extern "C" Direction ricochey_stick_suivre(Direction,Direction,float);
extern "C" bool ricochey_stick_intention(Direction);

FVector2D FRicocheyGamepadControls::ShapeStick(const FVector2D& v) {
    return vecteur(ricochey_stick_courbe(brut(v)));
}
FVector2D FRicocheyGamepadControls::SmoothStick(const FVector2D& a,const FVector2D& b,float dt) {
    return vecteur(ricochey_stick_suivre(brut(a),brut(b),dt));
}
bool FRicocheyGamepadControls::HasDirectionalIntent(const FVector2D& v) {
    return ricochey_stick_intention(brut(v));
}
