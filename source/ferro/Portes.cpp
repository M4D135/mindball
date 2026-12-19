#include "Portes.hpp"

namespace {
constexpr float UE_KINDA_SMALL_NUMBER=1.e-4f;
constexpr double UE_DOUBLE_KINDA_SMALL_NUMBER=1.e-4;
struct FVector {
    double X,Y,Z;
    FVector(double x,double y,double z):X(x),Y(y),Z(z){}
    FVector operator-(const FVector& v) const {return {X-v.X,Y-v.Y,Z-v.Z};}
    FVector GetSafeNormal() const {
        const double q=X*X+Y*Y+Z*Z;
        if(q<1.e-8)return {0,0,0};
        const double d=std::sqrt(q);return {X/d,Y/d,Z/d};
    }
    bool IsNearlyZero() const {return std::max({std::abs(X),std::abs(Y),std::abs(Z)})<=1.e-4;}
    static FVector CrossProduct(const FVector& a,const FVector& b){
        return {a.Y*b.Z-a.Z*b.Y,a.Z*b.X-a.X*b.Z,a.X*b.Y-a.Y*b.X};
    }
};
struct FBox2D { FVector2D Min,Max; bool bIsValid=true; };
struct FProcMeshTangent {FVector Tangent;bool Flip;};
struct FRicocheyGateMeshData {
    TArray<FVector> Vertices,Normals;
    TArray<int32> Triangles;
    TArray<FVector2D> UV0;
    TArray<FProcMeshTangent> Tangents;
    void Reset();
    bool IsConsistent() const;
};
struct FRicocheyGateGeometry {
    static constexpr float MinimumThickness=40.f,MaximumThickness=700.f;
    static bool BuildWallMesh(const FBox2D&,float,const TArray<FRicocheyHoleData>&,FRicocheyGateMeshData&);
};
namespace Algo {template<class T> void Reverse(TArray<T>& a){std::reverse(a.begin(),a.end());}}
#include "Portes.inc"
}

std::vector<portes::Sommet> portes::maillage(float hX,float hY,float epaisseur,const TArray<FRicocheyHoleData>& ouvertures){
    FRicocheyGateMeshData m;
    if(!FRicocheyGateGeometry::BuildWallMesh({{-hX,-hY},{hX,hY}},epaisseur,ouvertures,m))
        return {};
    std::vector<Sommet> s;
    s.reserve(m.Triangles.Num());
    for(int i:m.Triangles){
        const auto& p=m.Vertices[i];const auto& n=m.Normals[i];const auto& uv=m.UV0[i];
        const auto& t=m.Tangents[i].Tangent;
        // Les manches ont V dans l'axe du tunnel ; les faces, dans le plan XY.
        const float manche=std::abs(n.X)<.5?1.f:0.f;
        s.push_back({{float(p.Y),float(-p.Z),float(p.X),float(uv.X)},
                     {float(n.Y),float(-n.Z),float(n.X),float(uv.Y)},
                     {float(t.Y),float(-t.Z),float(t.X),manche}});
    }
    return s;
}
