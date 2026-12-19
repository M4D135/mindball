#include "Misc/AutomationTest.h"
#include "RicocheySimulation.h"
#include "RicocheyOriginalArtSpec.h"

#if !WITH_DEV_AUTOMATION_TESTS || UE_BUILD_SHIPPING
#error "Build tests with -DWITH_DEV_AUTOMATION_TESTS=1 -DUE_BUILD_SHIPPING=0"
#endif

// Each source file has private helpers, some sharing the same name.
namespace simulation {
#include "../heritage/moteur/Private/Tests/RicocheySimulationTests.cpp"
}
namespace feel {
#include "../heritage/moteur/Private/Tests/RicocheyFeelTests.cpp"
}
namespace basics {
#include "../heritage/moteur/Private/Tests/RicocheyGameplayBasesTests.cpp"
}
namespace multiball {
#include "../heritage/moteur/Private/Tests/RicocheyMultiBallTests.cpp"
}
namespace powers {
#include "../heritage/moteur/Private/Tests/RicocheyPhase2PowerUpTests.cpp"
}
namespace events {
#include "../heritage/moteur/Private/Tests/RicocheySimEventTests.cpp"
}
namespace art {
#include "../heritage/moteur/Private/Tests/RicocheyOriginalArtParityTests.cpp"
}

int main() { return runRicocheyTests(); }
