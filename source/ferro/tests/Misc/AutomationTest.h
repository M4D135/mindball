#pragma once
// Portable runner for Ricochey's original C++ automation tests.
// Compiled only for a test executable.
#include "CoreMinimal.h"
#include <iostream>

namespace ricochey_tests {
struct Case {
    const char* name;
    bool (*run)();
};
inline auto& cases() {
    static std::vector<Case> tests;
    return tests;
}
struct Register {
    Register(const char* name,bool (*run)()) { cases().push_back({name,run}); }
};
struct Checks {
    int errors=0;
    void AddError(const FString& text) { ++errors; std::cerr << "  " << text << '\n'; }
    void AddInfo(const FString& text) { std::cout << "  " << text << '\n'; }
    bool TestTrue(const FString& label,bool value) {
        if(!value) AddError(label);
        return value;
    }
    bool TestFalse(const FString& label,bool value) { return TestTrue(label,!value); }
    template<class T,class U> bool TestEqual(const FString& label,const T& a,const U& b) {
        return TestTrue(label,a==b);
    }
    template<class T,class U,class V> bool TestEqual(const FString& label,T a,U b,V tolerance) {
        return TestTrue(label,FMath::Abs(a-b)<=tolerance);
    }
    template<class T,class U> bool TestNotEqual(const FString& label,const T& a,const U& b) {
        return TestTrue(label,a!=b);
    }
};
}
#define IMPLEMENT_SIMPLE_AUTOMATION_TEST(Type,Label,Flags) \
    struct Type : ricochey_tests::Checks { bool RunTest(const FString&); }; \
    static const ricochey_tests::Register register_##Type(Label, []{ \
        Type test; return test.RunTest({}) && !test.errors; \
    });

inline int runRicocheyTests() {
    int success=0;
    const auto& tests=ricochey_tests::cases();
    for(const auto& test : tests) {
        const bool ok=test.run();
        if(ok) ++success;
        std::cout << (ok ? "OK   " : "FAIL ") << test.name << '\n';
    }
    std::cout << success << '/' << tests.size() << " tests Ricochey\n";
    return !tests.empty() && success==static_cast<int>(tests.size()) ? 0 : 1;
}
