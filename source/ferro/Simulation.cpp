// Recompile directly from the native game's single source of truth.
// The compatibility header supplies the small non-rendering vocabulary it uses.
#include "RicocheySimulation.h"
#include "RicocheyOriginalArtSpec.h"

// Several vector constructions consume two successive NextSignedUnit() values.
// C++ leaves argument evaluation order unspecified. List initialization enforces
// X then Y, matching the original golden replays on both Clang and GCC.
#define FVector2D(...) FVector2D{__VA_ARGS__}
#include "../unreal/Source/Ricochey/Private/RicocheySimulation.cpp"
#undef FVector2D
