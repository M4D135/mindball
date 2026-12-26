// Même grille, deux séries de mesures et mêmes entrées qu'en Metal.
// Les points d'entrée et leurs registres se trouvent dans programmes.json.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d11.h>
#include <d3dcompiler.h>
#include "CacheDX.hpp"
#include <wrl/client.h>
#undef TEXT
#undef interface
#include "../../OptiqueBilles.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace tripdx {
struct GardeU {
    uint32_t cols = 0, lignes = 0; float maille[2]{};
    float dt = 0, maintenant = 0, neuf = 1, compte = 6;
    float surface[2]{.12f, .22f}, battements[2]{5.f, 6.5f};
    float fondu = .25f, lache = .6f, nombre = 0, coupe = 0;
    scene::V billes[6]{}, rafale{4, .4f, 1, 1}, vitre{}, creux{}, objets{1, 0, 14, .5f}, cadre{};
    float devant[8]{};
};
static_assert(sizeof(GardeU) == 272);

class Garde {
    template<typename T> using Ptr = Microsoft::WRL::ComPtr<T>;
    using Lecture = ID3D11ShaderResourceView;
    using Ecriture = ID3D11UnorderedAccessView;
    enum Passe { Mesure, Compte, Largeur, Force, Liste, Etendre, Fondre, Trainee, Rendu, Nombre };
    struct Champ {
        Ptr<Lecture> lire;
        Ptr<Ecriture> ecrire;
        Ptr<ID3D11Buffer> tampon;
    };
    Ptr<ID3D11Device> gpu;
    Ptr<ID3D11ComputeShader> passes[Nombre];
    Ptr<ID3D11Buffer> param, etalon, camera, groupes;
    Ptr<ID3D11SamplerState> lisse, proche;
    Champ mesure, cases, champ, somme, memoires[2], liste, memoireTout, montree, casesRendu, correction, forces;
    GardeU u; unsigned derniere = 0;
    // La main : ses demi-tours sur chaque axe. Une vitre secouée fait clignoter tout ce qu'elle balaie : la lumière de son cadre est alors contenue.
    struct Axe { float extreme = 0, sens = 0, dates[4]{-9, -9, -9, -9}; unsigned k = 0; } axes[2];
    float net = 1, secoue = 0, depuisFilm = 9; // le cadre : 1 tel quel, 0 contenu ; la main : 1 elle secoue, les objets se calment aussi
    static void verifier(HRESULT hr,const char* operation) {
        if (FAILED(hr)) throw std::runtime_error(std::string("Garde Direct3D : ")+operation+" ("+std::to_string(hr)+")");
    }
    void constantes(Ptr<ID3D11Buffer>& b,UINT taille) {
        D3D11_BUFFER_DESC d{};
        d.ByteWidth=taille;
        d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        verifier(gpu->CreateBuffer(&d,nullptr,b.ReleaseAndGetAddressOf()),"constantes");
    }
    Champ tableau(UINT n,UINT pas) {
        Champ r;
        D3D11_BUFFER_DESC d{};
        d.ByteWidth=n*pas;
        d.StructureByteStride=pas;
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
        d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        verifier(gpu->CreateBuffer(&d,nullptr,r.tampon.GetAddressOf()),"tableau de mesures");
        D3D11_SHADER_RESOURCE_VIEW_DESC s{};
        s.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
        s.Buffer.NumElements=n;
        verifier(gpu->CreateShaderResourceView(r.tampon.Get(),&s,r.lire.GetAddressOf()),"lecture des mesures");
        D3D11_UNORDERED_ACCESS_VIEW_DESC v{};
        v.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;
        v.Buffer.NumElements=n;
        verifier(gpu->CreateUnorderedAccessView(r.tampon.Get(),&v,r.ecrire.GetAddressOf()),"écriture des mesures");
        return r;
    }
    Champ cible(UINT largeur,UINT hauteur,DXGI_FORMAT format) {
        Champ r;
        D3D11_TEXTURE2D_DESC d{};
        d.Width=largeur; d.Height=hauteur; d.ArraySize=1; d.MipLevels=1; d.Format=format;
        d.SampleDesc.Count=1;
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
        Ptr<ID3D11Texture2D> t;
        verifier(gpu->CreateTexture2D(&d,nullptr,t.GetAddressOf()),"texture");
        verifier(gpu->CreateShaderResourceView(t.Get(),nullptr,r.lire.GetAddressOf()),"lecture de la texture");
        verifier(gpu->CreateUnorderedAccessView(t.Get(),nullptr,r.ecrire.GetAddressOf()),"écriture de la texture");
        return r;
    }
    void reserver(ID3D11DeviceContext* ctx,UINT cols,UINT lignes) {
        const UINT n=cols*lignes;
        // GardeCase contient 63 valeurs de 32 bits. Les tampons de pixels
        // restent en float4 en HLSL 5, les deux textures sont en 16 bits.
        mesure=tableau(n,16); cases=tableau(n,252); champ=tableau(n,16);
        somme=tableau(n,16); montree=tableau(n,16); casesRendu=tableau(n,252);
        for (auto& m:memoires) m=tableau(n*64,16);
        memoireTout=tableau(n*64,16);
        liste=tableau(8,4);
        D3D11_BUFFER_DESC d{};
        d.ByteWidth=32;
        d.MiscFlags=D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS;
        verifier(gpu->CreateBuffer(&d,nullptr,groupes.ReleaseAndGetAddressOf()),"groupes indirects");
        forces=cible(cols,lignes,DXGI_FORMAT_R16G16_FLOAT);
        correction=cible(cols*8,lignes*8,DXGI_FORMAT_R16G16B16A16_FLOAT);
        const UINT zero[4]={};
        for (auto* b:{&liste,&cases,&casesRendu,&memoires[0],&memoires[1],&memoireTout})
            ctx->ClearUnorderedAccessViewUint(b->ecrire.Get(),zero);
        const float noir[4]={};
        ctx->ClearUnorderedAccessViewFloat(correction.ecrire.Get(),noir);
        u.cols=cols; u.lignes=lignes; u.neuf=1;
    }
public:
    void preparer(ID3D11Device* appareil,const std::filesystem::path& dossier) {
        gpu=appareil;
        const char* noms[Nombre]={"gardeMesure","gardeCompte","gardeLargeur","gardeForce","gardeListe",
                                  "gardeEtendre","gardeFondre","gardeTrainee","gardeRendu"};
        for (int i=0;i<Nombre;++i) {
            Ptr<ID3DBlob> code,erreur;
            const auto chemin=dossier/(std::string(noms[i])+".hlsl");
            const HRESULT hr=::tripdx::compilerDX(chemin.c_str(),nullptr,nullptr,noms[i],"cs_5_0",
                D3DCOMPILE_OPTIMIZATION_LEVEL2,0,code.GetAddressOf(),erreur.GetAddressOf());
            if (FAILED(hr)&&erreur) throw std::runtime_error(std::string(noms[i])+" : "+
                std::string(static_cast<const char*>(erreur->GetBufferPointer()),erreur->GetBufferSize()));
            verifier(hr,noms[i]);
            verifier(gpu->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,
                passes[i].ReleaseAndGetAddressOf()),noms[i]);
        }
        constantes(param,sizeof(GardeU));
        constantes(etalon,15*16);
        constantes(camera,sizeof(scene::Camera));
        D3D11_SAMPLER_DESC d{};
        d.AddressU=d.AddressV=d.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        d.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR; d.MaxLOD=D3D11_FLOAT32_MAX;
        d.ComparisonFunc=D3D11_COMPARISON_NEVER; d.MaxAnisotropy=1;
        verifier(gpu->CreateSamplerState(&d,lisse.ReleaseAndGetAddressOf()),"filtre linéaire");
        d.Filter=D3D11_FILTER_MIN_MAG_MIP_POINT;
        verifier(gpu->CreateSamplerState(&d,proche.ReleaseAndGetAddressOf()),"filtre ponctuel");
        u={};
    }
    void lier(ID3D11DeviceContext* ctx) const {
        ctx->PSSetConstantBuffers(3,1,param.GetAddressOf());
        Lecture* lectures[]={correction.lire.Get(),forces.lire.Get()};
        ctx->PSSetShaderResources(2,2,lectures);
        ctx->PSSetSamplers(0,1,lisse.GetAddressOf());
        ctx->PSSetSamplers(3,1,proche.GetAddressOf());
    }
    void passer(ID3D11DeviceContext* ctx,Lecture* imageHDR,Lecture* halo,const void* reglage,size_t taille,
                Lecture* profondeur,const scene::Scene& sc,float largeurSurHauteur,float dt,unsigned image,
                bool confort,bool tenue,bool film) {
        if (!gpu || !ctx || !imageHDR || !halo || !reglage || taille<15*16 || !(largeurSurHauteur>0))
            throw std::runtime_error("Paramètres du garde-fou Direct3D incomplets");
        constexpr UINT cols=128;
        const UINT lignes=std::clamp(UINT(std::ceil(cols/largeurSurHauteur-1e-4f)),1u,512u);
        if (!correction.ecrire || lignes!=u.lignes) reserver(ctx,cols,lignes);
        else u.neuf=image!=derniere+1 || u.maintenant>3600.f;
        derniere = image;
        u.maille[0] = 1.f / cols; u.maille[1] = largeurSurHauteur / cols;
        u.dt = std::clamp(dt, 0.f, .1f); u.maintenant = u.neuf > .5f ? 0.f : u.maintenant + u.dt;
        // Réglé sur vingt-quatre films (ECLAIRS.md) : le moins d'effet qui garde de la marge partout. En Confort, il intervient plus tôt.
        u.compte = confort ? 5 : 6; u.rafale.x = confort ? 3 : 4; u.fondu = confort ? .35f : .25f;
        u.surface[0] = confort ? .10f : .12f; u.surface[1] = confort ? .20f : .22f;
        u.battements[0] = confort ? 4.f : 5.f; u.battements[1] = confort ? 6.f : 6.5f;
        u.objets.x = profondeur ? 1.f : 0.f; u.objets.y = sc.reflet.raquette.z - 60.f - sc.vue.oeil.z; // le reflet de la vitre se cherche 60 cm derrière elle (Scene.hpp)
        u.rafale.z = largeurSurHauteur; vitre(sc); billes(sc, tenue);
        u.cadre.w = sc.vue.monde.y / std::max(sc.vue.projection.z, 1.f); u.cadre.z = u.cadre.w * sc.vue.projection.x / std::max(sc.vue.projection.y, 1.f);
        depuisFilm = film ? 0.f : depuisFilm + u.dt;
        const float veut = confort ? 1.f : std::max({1.f - net, secoue, std::clamp((depuisFilm - .7f) / .4f, 0.f, 1.f)});
        u.rafale.w = u.neuf > .5f ? veut : std::max(veut, u.rafale.w - u.dt / .25f);
        ctx->UpdateSubresource(etalon.Get(),0,nullptr,reglage,0,0);
        ctx->UpdateSubresource(camera.Get(),0,nullptr,&sc.vue,0,0);
        ctx->UpdateSubresource(param.Get(),0,nullptr,&u,0,0);
        ctx->CSSetConstantBuffers(1,1,etalon.GetAddressOf());
        ctx->CSSetConstantBuffers(2,1,param.GetAddressOf());
        ctx->CSSetConstantBuffers(10,1,camera.GetAddressOf());
        ctx->CSSetSamplers(0,1,lisse.GetAddressOf());
        ctx->CSSetSamplers(3,1,proche.GetAddressOf());
        // Un même champ est tour à tour en lecture et en écriture. Délier
        // explicitement les vues, y compris celles de l'image précédente.
        Lecture* vides[28]={};
        Ecriture* libres[4]={};
        ctx->PSSetShaderResources(2,2,vides);
        const auto lancer=[&](Passe p,Champ& compte,Champ& entree) {
            Lecture* t[28]={}; Ecriture* b[4]={};
            switch (p) {
            case Mesure: t[0]=imageHDR; t[1]=halo; b[0]=mesure.ecrire.Get(); break;
            case Compte: t[19]=entree.lire.Get(); b[0]=compte.ecrire.Get(); b[1]=champ.ecrire.Get(); break;
            case Largeur: t[21]=champ.lire.Get(); b[0]=somme.ecrire.Get(); break;
            case Force: t[22]=somme.lire.Get(); b[0]=compte.ecrire.Get(); b[1]=liste.ecrire.Get(); break;
            case Liste: b[0]=liste.ecrire.Get(); break;
            case Etendre: t[20]=cases.lire.Get(); t[27]=casesRendu.lire.Get(); b[1]=champ.ecrire.Get(); break;
            case Fondre: t[21]=champ.lire.Get(); t[24]=liste.lire.Get(); b[0]=cases.ecrire.Get(); b[3]=forces.ecrire.Get(); break;
            case Trainee:
                t[0]=imageHDR; t[1]=halo; t[3]=forces.lire.Get(); t[4]=profondeur;
                t[20]=cases.lire.Get(); t[23]=memoires[image&1].lire.Get();
                b[0]=memoires[~image&1].ecrire.Get(); b[1]=memoireTout.ecrire.Get(); b[2]=correction.ecrire.Get();
                break;
            case Rendu: t[2]=correction.lire.Get(); t[19]=mesure.lire.Get(); t[20]=cases.lire.Get(); b[0]=montree.ecrire.Get(); break;
            default: throw std::logic_error("Passe du garde-fou inconnue");
            }
            ctx->CSSetShader(passes[p].Get(),nullptr,0);
            ctx->CSSetShaderResources(0,28,t);
            ctx->CSSetUnorderedAccessViews(0,4,b,nullptr);
            if (p==Compte) ctx->Dispatch((cols*lignes+63)/64,1,1);
            else if (p==Liste) ctx->Dispatch(1,1,1);
            else if (p==Trainee) ctx->DispatchIndirect(groupes.Get(),0);
            else ctx->Dispatch((cols+7)/8,(lignes+7)/8,1);
            ctx->CSSetUnorderedAccessViews(0,4,libres,nullptr);
            ctx->CSSetShaderResources(0,28,vides);
            if (p==Liste) ctx->CopyResource(groupes.Get(),liste.tampon.Get());
        };
        for (int i=0;i<Nombre;++i) lancer(Passe(i),cases,mesure);
        GardeU v = u; v.coupe = 1; v.compte = confort ? 4 : 5; v.rafale.x = confort ? 3 : 4; v.lache = .4f;
        v.surface[0] = confort ? .10f : .16f; v.surface[1] = confort ? .18f : .23f; v.battements[0] = confort ? 3.f : 4.5f; v.battements[1] = confort ? 5.f : 6.f;
        ctx->UpdateSubresource(param.Get(),0,nullptr,&v,0,0);
        for (Passe p:{Compte,Largeur,Force}) lancer(p,casesRendu,montree);
        ctx->CSSetShader(nullptr,nullptr,0);
        ctx->UpdateSubresource(param.Get(),0,nullptr,&u,0,0);
    }
private:
    // Les boules, là où elles sont dessinées : le garde-fou ne touche pas à celles qui volent. Posée sur la vitre, la boule suit son sort ;
    // passée derrière elle, elle est perdue.
    void billes(const scene::Scene& sc, bool tenue) {
        const auto& r = sc.reflet.raquette; const float plan = r.z - 60.f;
        int n = 0, posee = -1; float ecart = 1e9f; // avec deux ou trois boules, une seule est posée : la plus proche du milieu de la vitre
        for (const auto& o : sc.objets) {
            if (n == 6) break;
            if (int(o.pose.centre.w) != scene::Chrome) continue;
            const auto p = optiquebilles::projeter(sc.vue, o.pose);
            if (!p) continue;
            const float z = o.pose.centre.z - sc.vue.oeil.z, rayon = .5f * std::max({o.pose.taille.x, o.pose.taille.y, o.pose.taille.z});
            const auto& b = o.pose.centre; const float d = std::hypot(b.x - r.x, b.y - r.y) + std::abs(b.z - plan - rayon);
            if (tenue && d < std::min(ecart, 3.f * rayon)) { posee = n; ecart = d; }
            u.devant[n] = z - 2.f * rayon;
            u.billes[n++] = {p->x, p->y, rayon / std::max(2.f, z),
                std::clamp(1.f + (b.z - plan) / 60.f, 0.f, 1.f)};
        }
        if (posee >= 0) u.billes[posee].w *= net * (1.f - secoue);
        u.nombre = float(n);
    }
    // Le cadre de la vitre du joueur, de sa face avant au bord du trou de sa face arrière.
    void vitre(const scene::Scene& sc) {
        const auto& c = sc.vue; const auto& r = sc.reflet.raquette;
        if (u.dt > 0.f || u.neuf > .5f) secousse(r.x, r.y); // en pause, rien ne se compte
        u.vitre = {}; u.creux = {0, 0, 0, secoue}; u.cadre = {};
        int traverses = 0; // deux par vitre, au plan de la vitre : les anneaux de lumière sont faits de la même matière
        for (const auto& o : sc.objets) traverses += int(o.pose.centre.w) == scene::Cadre && o.pose.taille.y < o.pose.taille.x && std::abs(o.pose.centre.z - r.z + 60.f) < .5f;
        for (const auto& o : sc.objets) { // une traverse de la vraie vitre, pas d'une jumelle ; les montants, eux, raccourcissent quand elle file
            const auto& p = o.pose; const float a = .5f * p.taille.x, b = p.taille.y;
            if (int(p.centre.w) != scene::Cadre || b >= a || std::abs(p.centre.x - r.x) > .5f ||
                std::abs(std::abs(p.centre.y - r.y) - (a - .5f * b)) > .5f) continue;
            const auto projeter = [&](float demi, float z) {
#ifdef RICOCHEY_VOYAGE_VIRAGE
                if (optiquevirage::actif(c, z)) return optiquevirage::raquette(c, r.x, r.y, demi, z);
#endif
                const float d = std::max(2.f, z - c.oeil.z), sv = .5f * c.projection.z / (c.monde.y * d), su = sv * c.projection.y / c.projection.x;
                return scene::V{.5f + (r.x - c.oeil.x) * su, .5f + (r.y - c.oeil.y) * sv, demi * su, demi * sv};
            };
            u.vitre = projeter(a, p.centre.z - .5f * p.taille.z);
            if (u.objets.x > .5f) u.objets.x = traverses >= 8 ? 3.f : traverses >= 4 ? 2.f : 1.f;
            const auto trou = projeter(a - b, p.centre.z + .5f * p.taille.z);
            u.creux = {trou.z, trou.w, 0, secoue}; u.cadre = {std::clamp(p.teinte.w, 0.f, 1.f), 1.f - net * (1.f - secoue)};
            return;
        }
    }
    // Ses demi-tours dans la dernière seconde : à deux le cadre est tel quel, à quatre il est contenu. Deux en moins d'une demi-seconde, ou trois
    // dans la seconde : la main secoue. Il faut le voir tôt : à trois allers-retours par seconde, la limite est atteinte en 0,4 s.
    void secousse(float x, float y) {
        constexpr float course = 30.f; // cm : en deçà, ce n'est pas un demi-tour
        if (u.neuf > .5f) { axes[0] = {x}; axes[1] = {y}; net = 1; secoue = 0; }
        const float place[2]{x, y}; int tours = 0, vite = 0;
        for (int i = 0; i < 2; ++i) {
            auto& q = axes[i]; const float v = place[i];
            if (q.sens == 0) { if (std::abs(v - q.extreme) > course) { q.sens = v > q.extreme ? 1.f : -1.f; q.extreme = v; } }
            else if ((v - q.extreme) * q.sens > 0) q.extreme = v;
            else if ((q.extreme - v) * q.sens > course) { q.sens = -q.sens; q.extreme = v; q.dates[q.k++ % 4] = u.maintenant; }
            int n = 0, m = 0; for (float t : q.dates) { n += t > u.maintenant - 1.1f; m += t > u.maintenant - .45f; }
            tours = std::max(tours, n); vite = std::max(vite, m);
        }
        const bool agite = vite >= 2 || tours >= 3;
        secoue += ((agite ? 1.f : 0.f) - secoue) * (1.f - std::exp(-u.dt / (agite ? .03f : .3f)));
        const float s = std::clamp((float(tours) - 1.5f) / 2.f, 0.f, 1.f), cible = 1.f - s * s * (3.f - 2.f * s);
        net += (cible - net) * (1.f - std::exp(-u.dt / .1f));
    }
};
}
