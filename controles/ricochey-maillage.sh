#!/bin/bash
# Arguments : source/ferro avant le patch maillage, après le patch, répertoire de travail.
set -eu
avant=$1; nouveau=$2; tmp=$3
mkdir -p "$tmp"
python3 "$nouveau/niveaux.py" "$tmp"
cat > "$tmp/reference.cpp" <<'CPP'
#include "Portes.hpp"
namespace portes {
std::vector<Sommet> reference(float,float,float,const TArray<FRicocheyHoleData>&);
}
CPP
sed 's/portes::maillage(/portes::reference(/' "$avant/Portes.cpp" >> "$tmp/reference.cpp"
cat > "$tmp/verification.cpp" <<'CPP'
#include "Portes.hpp"
#include <cstdio>
#include <cstring>
#include <cstdlib>
namespace portes {
std::vector<Sommet> reference(float,float,float,const TArray<FRicocheyHoleData>&);
}
static size_t totalCas=0,totalSommets=0;
static auto verifier(float w,float h,float e,const TArray<FRicocheyHoleData>& trous){
    auto a=portes::reference(w,h,e,trous);
    auto b=portes::maillage(w,h,e,trous);
    ++totalCas;
    totalSommets+=a.size();
    if(a.size()!=b.size() || (!a.empty() && std::memcmp(a.data(),b.data(),a.size()*sizeof(a[0])))){
        fprintf(stderr,"Cas %zu, sommets origine %zu, Rust %zu\n",totalCas,a.size(),b.size());
        for(const auto& t:trous)fprintf(stderr,"x=%f y=%f w=%f h=%f angle=%f\n",t.X,t.Y,t.Width,t.Height,t.Rotation);
        for(size_t i=0;i<std::min(a.size(),b.size());++i) if(std::memcmp(&a[i],&b[i],sizeof(a[i]))){
            float x[12],y[12];
            memcpy(x,&a[i],sizeof(x)); memcpy(y,&b[i],sizeof(y));
            for(int j=0;j<12;++j)if(std::memcmp(&x[j],&y[j],4))
                fprintf(stderr,"Sommet %zu, champ %d, %a / %a\n",i,j,x[j],y[j]);
            break;
        }
        exit(1);
    }
    return b;
}
CPP
sed -e 's/portes::maillage(/verifier(/g' -e 's/^int main(.*/void niveaux(){/' "$nouveau/tests/Portes.cpp" >> "$tmp/verification.cpp"
cat >> "$tmp/verification.cpp" <<'CPP'

int main(){
    niveaux();
    for(const char* type:{"rect","rectangle","ellipse","circle","round","triangle","diamond","losange","autre"}){
        for(int i=0;i<36;++i){
            FRicocheyHoleData t,u;
            t.Shape=type;t.X=i*33-552;t.Y=13*(i%13)-77;t.Width=110+i*7.25f;t.Height=320-i*2.7f;
            t.Rotation=i%4?i*11.37f-175.f:0.f;
            u.Shape="rectangle";u.X=42;u.Y=-47;u.Width=220;u.Height=170;u.Rotation=-12;
            verifier(462,260,i*22,{t});
            verifier(462,260,i*22,{t,u});
        }
    }
    printf("%zu comparaisons, %zu sommets, %zu octets identiques.\n",totalCas,totalSommets,totalSommets*sizeof(portes::Sommet));
}
CPP
xcrun clang++ -std=c++20 -O2 -ffp-contract=off -I"$nouveau" -I"$nouveau/heritage/moteur/Public" -I"$tmp" -I"$nouveau/heritage/regles" \
    "$tmp/reference.cpp" "$tmp/verification.cpp" "$nouveau/Portes.cpp" "$nouveau/Niveaux.cpp" \
    "${FERRO_RUST_LIB:?}/libricochey.a" "@$(cd "$(dirname "$0")" && pwd)/liens-mac.rsp" -o "$tmp/portes"
"$tmp/portes"
