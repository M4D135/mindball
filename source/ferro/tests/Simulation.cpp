#include "Misc/AutomationTest.h"
#include "RicocheySimulation.h"
#include "RicocheyOriginalArtSpec.h"

#if !WITH_DEV_AUTOMATION_TESTS || UE_BUILD_SHIPPING
#error "Build tests with -DWITH_DEV_AUTOMATION_TESTS=1 -DUE_BUILD_SHIPPING=0"
#endif

// Each source file has private helpers, some sharing the same name.
namespace simulation {
#include "../../unreal/Source/Ricochey/Private/Tests/RicocheySimulationTests.cpp"
}
namespace feel {
#include "../../unreal/Source/Ricochey/Private/Tests/RicocheyFeelTests.cpp"
}
namespace basics {
#include "../../unreal/Source/Ricochey/Private/Tests/RicocheyGameplayBasesTests.cpp"
}
namespace multiball {
#include "../../unreal/Source/Ricochey/Private/Tests/RicocheyMultiBallTests.cpp"
}
namespace powers {
#include "../../unreal/Source/Ricochey/Private/Tests/RicocheyPhase2PowerUpTests.cpp"
}
namespace events {
#include "../../unreal/Source/Ricochey/Private/Tests/RicocheySimEventTests.cpp"
}
namespace art {
#include "../../unreal/Source/Ricochey/Private/Tests/RicocheyOriginalArtParityTests.cpp"
}

int main() { return runRicocheyTests(); }
