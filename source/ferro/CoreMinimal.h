#pragma once
#define RICOCHEY_FERRO_CORE 1
// Portable C++20 subset used by the original Ricochey gameplay sources.
// No Unreal headers, runtime, object system or platform SDK are required.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cctype>
#include <cstdio>
#include <limits>
#include <map>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#ifndef UE_BUILD_SHIPPING
#define UE_BUILD_SHIPPING 1
#endif
#define RICOCHEY_API
#define TEXT(x) x
using int16 = std::int16_t;
using int32 = std::int32_t;
// Keep the %lld / %llx formats in the original replay logs correct on LP64.
using int64 = long long;
using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using uint64 = unsigned long long;
static_assert(sizeof(uint64)==8);
using TCHAR = char;
constexpr int32 INDEX_NONE = -1;
constexpr float PI = std::numbers::pi_v<float>;
constexpr float KINDA_SMALL_NUMBER = 1.e-4f;
constexpr double UE_DOUBLE_SMALL_NUMBER = 1.e-8;
inline uint32 HashCombineFast(uint32 a,uint32 b) {
    return a ^ (b + 0x9e3779b9u + (a<<6) + (a>>2));
}
template<class T> struct TNumericLimits {
    static constexpr T Max() { return std::numeric_limits<T>::max(); }
};
template<class T> constexpr T&& MoveTemp(T& x) { return std::move(x); }

// All strings in this adapter are already UTF-8. Token comparisons are ASCII.
enum class ESearchCase { CaseSensitive, IgnoreCase };
template<class T> struct TArray;
struct FString : std::string {
    using std::string::string;
    FString(std::string s) : std::string(std::move(s)) {}
    const char* operator*() const { return c_str(); }
    bool IsEmpty() const { return empty(); }
    int32 Len() const { return static_cast<int32>(size()); }
    bool IsNone() const { return empty(); }
    FString ToString() const { return *this; }
    bool StartsWith(const FString& prefix, ESearchCase mode=ESearchCase::CaseSensitive) const {
        return mode==ESearchCase::CaseSensitive?starts_with(prefix):ToLower().starts_with(prefix.ToLower());
    }
    FString Mid(int32 pos) const { return substr(std::clamp<size_t>(size_t(std::max(0,pos)),0,size())); }
    void ParseIntoArray(TArray<FString>& out,const TCHAR* del,bool ignorerVides) const;
    int32 Compare(const FString& other,ESearchCase mode=ESearchCase::CaseSensitive) const {
        return mode==ESearchCase::CaseSensitive ? compare(other) : ToLower().compare(other.ToLower());
    }
    template<class Items> static FString Join(const Items& items,const FString& separator) {
        FString result;
        bool first=true;
        for(const auto& item : items) {
            if(!first) result+=separator;
            first=false;
            result+=item;
        }
        return result;
    }
    static char Lower(unsigned char c) { return static_cast<char>(std::tolower(c)); }
    FString ToLower() const {
        FString s(*this);
        std::transform(begin(),end(),s.begin(),Lower);
        return s;
    }
    bool Equals(const FString& s, ESearchCase mode = ESearchCase::CaseSensitive) const {
        if (mode == ESearchCase::CaseSensitive) return *this == s;
        return size()==s.size() && std::equal(begin(),end(),s.begin(),[](char a,char b){
            return Lower(a)==Lower(b);
        });
    }
    FString& TrimStartAndEndInline() {
        erase(0,find_first_not_of(" \t\r\n"));
        erase(find_last_not_of(" \t\r\n")+1);
        return *this;
    }
    FString TrimStartAndEnd() const { return FString(*this).TrimStartAndEndInline(); }
    void ReplaceInline(const FString& from, const FString& to) {
        if(from.empty()) return;
        for(size_t i=0; (i=find(from,i))!=npos; i+=to.size()) replace(i,from.size(),to);
    }
    bool RemoveFromStart(const FString& prefix) {
        if (!starts_with(prefix)) return false;
        erase(0,prefix.size());
        return true;
    }
    template<class... Args> static FString Printf(const char* fmt, Args... args) {
        const int n = std::snprintf(nullptr,0,fmt,args...);
        if(n<=0) return {};
        FString out(static_cast<size_t>(n),'\0');
        std::snprintf(out.data(),out.size()+1,fmt,args...);
        return out;
    }
};
using FName = FString;
struct FTCHARToUTF8 {
    explicit FTCHARToUTF8(const char* p) : text(p), length(static_cast<int32>(std::strlen(p))) {}
    const char* Get() const { return text; }
    int32 Length() const { return length; }
private:
    const char* text;
    int32 length;
};

template<class K,class V> struct TMap : std::map<K,V> {
    using std::map<K,V>::map;
    const V* Find(const K& key) const {
        auto it=this->find(key);
        return it==this->end()? nullptr : &it->second;
    }
};

template<class T> struct TArray : std::vector<T> {
    using std::vector<T>::vector;
    int32 Num() const { return static_cast<int32>(this->size()); }
    bool IsEmpty() const { return this->empty(); }
    bool IsValidIndex(int32 i) const { return i>=0 && i<Num(); }
    void Reset(int32 n=0) { this->clear(); this->reserve(n); }
    void Reserve(int32 n) { this->reserve(n); }
    void Init(const T& x,int32 n) { this->assign(n,x); }
    void SetNum(int32 n) { this->resize(n); }
    void SetNumUninitialized(int32 n) { this->resize(n); }
    void SetNumZeroed(int32 n) { this->resize(n,T{}); }
    T* GetData() { return this->data(); }
    const T* GetData() const { return this->data(); }
    int32 Add(const T& x) { this->push_back(x); return Num()-1; }
    int32 Add(T&& x) { this->push_back(std::move(x)); return Num()-1; }
    decltype(auto) AddDefaulted_GetRef() { return this->emplace_back(); }
    bool Contains(const T& item) const {
        return std::find(this->begin(),this->end(),item)!=this->end();
    }
    template<class... Args> int32 Emplace(Args&&... args) {
        this->emplace_back(std::forward<Args>(args)...);
        return Num()-1;
    }
    void Pop() { this->pop_back(); }
    void Sort() { std::sort(this->begin(),this->end()); }
    void RemoveAt(int32 i,int32 count=1) { this->erase(this->begin()+i,this->begin()+i+count); }
    decltype(auto) Last(int32 i=0) { return (*this)[Num()-i-1]; }
    decltype(auto) Last(int32 i=0) const { return (*this)[Num()-i-1]; }
    void Append(const TArray& items) { this->insert(this->end(),items.begin(),items.end()); }
    template<class P> void Sort(P p) { std::sort(this->begin(),this->end(),p); }
    template<class P> const T* FindByPredicate(P p) const {
        auto it=std::find_if(this->begin(),this->end(),p);
        return it==this->end()? nullptr : &*it;
    }
    template<class P> T* FindByPredicate(P p) {
        auto it=std::find_if(this->begin(),this->end(),p);
        return it==this->end()? nullptr : &*it;
    }
    template<class P> bool ContainsByPredicate(P p) const {
        return std::any_of(this->begin(),this->end(),p);
    }
};

inline void FString::ParseIntoArray(TArray<FString>& out,const TCHAR* del,bool ignorerVides) const {
    out.Reset();
    const std::string_view separateur(del);
    if(separateur.empty()){if(!ignorerVides||!empty())out.Add(*this);return;}
    for(size_t debut=0;;){
        const size_t fin=find(separateur,debut);
        if(!ignorerVides||debut!=(fin==npos?size():fin))out.Add(substr(debut,fin-debut));
        if(fin==npos)break;
        debut=fin+separateur.size();
    }
}

namespace FMath {
template<class T,class U> constexpr auto Max(T x,U y) { return x>=y?x:y; }
template<class T,class U> constexpr auto Min(T x,U y) { return x<=y?x:y; }
template<class T,class U,class V> constexpr auto Clamp(T x,U a,V b) { return x<a?a:x>b?b:x; }
template<class T> constexpr auto Abs(T x) { return std::abs(x); }
template<class T> constexpr T Sign(T x) { return T((x>0)-(x<0)); }
template<class T> auto Sin(T a) { return std::sin(a); }
template<class T> auto Cos(T a) { return std::cos(a); }
template<class T> auto Sqrt(T a) { return std::sqrt(a); }
template<class T> auto Exp(T a) { return std::exp(a); }
template<class T> auto Log2(T a) { return std::log2(a); }
template<class T,class U> auto Pow(T a,U b) { return std::pow(a,b); }
template<class T,class U> auto Fmod(T a,U b) { return std::fmod(a,b); }
template<class T> auto Frac(T a) { return a-std::trunc(a); }
template<class T> auto DegreesToRadians(T a) { return a*(std::numbers::pi_v<T>/T(180)); }
template<class T> bool IsFinite(T x) { return std::isfinite(x); }
template<class T> bool IsNearlyZero(T x,double tol=1.e-8) { return Abs(x)<=tol; }
template<class T,class U> bool IsNearlyEqual(T a,U b,double tol=1.e-8) { return IsNearlyZero(a-b,tol); }
template<class T> int32 CeilToInt(T x) { return static_cast<int32>(std::ceil(x)); }
template<class T> int32 FloorToInt(T x) { return static_cast<int32>(std::floor(x)); }
inline float FloorToFloat(float x) { return std::floor(x); }
inline double FloorToDouble(double x) { return std::floor(x); }
template<class T> int32 RoundToInt(T x) { return FloorToInt(x+0.5); }
inline int64 RoundToInt64(double x) { return static_cast<int64>(std::floor(x+0.5)); }
inline float RoundToFloat(float x) { return std::floor(x+0.5f); }
template<class T,class U,class V> auto Lerp(T a,U b,V alpha) { return a+(b-a)*alpha; }
template<class T> T SmoothStep(T a,T b,T x) {
    if(x<=a) return T(0);
    if(x>=b) return T(1);
    const T t=(x-a)/(b-a);
    return t*t*(T(3)-T(2)*t);
}
inline float FInterpConstantTo(float from,float to,float dt,float speed) {
    const float d=to-from;
    return d*d<1.e-8f?to:from+Clamp(d,-speed*dt,speed*dt);
}
}

// UE5's FVector2D is double precision even when fed floats by the simulation.
struct FVector2D {
    double X=0,Y=0;
    constexpr FVector2D()=default;
    constexpr FVector2D(double x,double y): X(x),Y(y) {}
    static const FVector2D ZeroVector;
    constexpr bool operator==(const FVector2D&) const = default;
    constexpr FVector2D operator+(FVector2D b) const { return {X+b.X,Y+b.Y}; }
    constexpr FVector2D operator-(FVector2D b) const { return {X-b.X,Y-b.Y}; }
    constexpr FVector2D operator*(double k) const { return {X*k,Y*k}; }
    constexpr FVector2D operator/(double k) const { return {X/k,Y/k}; }
    friend constexpr FVector2D operator*(double k,FVector2D v) { return v*k; }
    FVector2D& operator+=(FVector2D b) { return *this=*this+b; }
    FVector2D& operator-=(FVector2D b) { return *this=*this-b; }
    FVector2D& operator*=(double k) { return *this=*this*k; }
    static double Distance(FVector2D a,FVector2D b){return (a-b).Size();}
    FVector2D GetClampedToMaxSize(double maximum) const {
        if(maximum<1.e-4)return ZeroVector;
        const auto q=SizeSquared();
        return q>maximum*maximum?*this*(maximum/std::sqrt(q)):*this;
    }
    double SizeSquared() const { return X*X+Y*Y; }
    double Size() const { return std::sqrt(SizeSquared()); }
    bool IsNearlyZero(double tol=1.e-4) const { return std::abs(X)<=tol && std::abs(Y)<=tol; }
    bool Equals(FVector2D b,double tol=1.e-4) const { return (*this-b).IsNearlyZero(tol); }
    FVector2D GetRotated(double degrees) const {
        const double a=FMath::DegreesToRadians(degrees), c=std::cos(a), s=std::sin(a);
        return {c*X-s*Y,s*X+c*Y};
    }
};
inline constexpr FVector2D FVector2D::ZeroVector{};

struct FColor {
    uint8 R=0,G=0,B=0,A=255;
    static FColor FromHex(FString s) {
        s.RemoveFromStart("#");
        if (s.size()!=6 && s.size()!=8) return {};
        auto channel=[&](size_t i) {
            auto digit=[](char x) { return x<='9'?x-'0':FString::Lower(x)-'a'+10; };
            return static_cast<uint8>(digit(s[i])*16+digit(s[i+1]));
        };
        return {channel(0),channel(2),channel(4),s.size()==8?channel(6):uint8(255)};
    }
};
struct FLinearColor {
    float R=0,G=0,B=0,A=1;
    constexpr FLinearColor()=default;
    constexpr FLinearColor(float r,float g,float b,float a=1): R(r),G(g),B(b),A(a) {}
    static const FLinearColor White;
    static FLinearColor FromSRGBColor(FColor c) {
        auto linear=[](uint8 b) {
            float x=b/255.f;
            return x<=0.04045f?x/12.92f:std::pow((x+0.055f)/1.055f,2.4f);
        };
        return {linear(c.R),linear(c.G),linear(c.B),c.A/255.f};
    }
    static FLinearColor MakeFromHSV8(uint8 h,uint8 s,uint8 v) {
        const float phase=h*(6.f/255.f);
        auto component=[&](float offset) {
            const float k=std::fmod(phase+offset,6.f);
            return v/255.f*(1.f-s/255.f*std::clamp(std::min(k,4.f-k),0.f,1.f));
        };
        return {component(5),component(3),component(1)};
    }
};
inline constexpr FLinearColor FLinearColor::White{1,1,1,1};
