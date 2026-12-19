#include "RicocheyProgress.h"
#include "RicocheyUserSettings.h"
#include <cstdlib>

namespace {
constexpr int32 MAX_int32=std::numeric_limits<int32>::max();
struct FChar {static bool IsDigit(char c){return c>='0'&&c<='9';}};
struct FCString {static int64 Atoi64(const char* s){return std::strtoll(s,nullptr,10);}};
}
#include "Progression.inc"
