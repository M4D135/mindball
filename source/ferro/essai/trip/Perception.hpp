// Passe plein écran de perception selon le produit consommé.
// Modèle de Garde.hpp : preparer(gpu, lib), passer(...) rend la texture transformée (ou scene inchangée).
// Variables d'essai :
//   TRIP_PERCEPTION=non : coupe la passe (retourne scene telle quelle).
//   TRIP_PERCEPTION_PRODUIT=buvard|champignons|neon|herbe|datura : force le produit.
//   TRIP_PERCEPTION_DELIRE=0|1|2 : force le délire.
#pragma once
#import <Metal/Metal.h>
#include "../../Scene.hpp"
#include "ImageTrip.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace imagetrip {

struct alignas(16) PerceptionU {
    float force = 0, neuf = 1, confort = 0, dt = 0;
    float poids0[4]{};     // herbe, buvard, champignons, neon
    float poids1[4]{};     // datura, battementCoeur, niveauLisse, majHist
    float echoAge[4]{-1, -1, -1, 0};
    float trailUV[8][4]{}; // xy, radV (<=0 inactif), age
    float chocUV[4][4]{};  // xy, age (<0 inactif), sorte
    float delires[4]{};    // lequel : herbe, buvard, champignons, neon
    float extra[4]{};      // datura ; disco, arc-en-ciel, coton (0..1)
};
static_assert(sizeof(PerceptionU) == 288);
// Ce qu'il a ramassé et qui se voit : disco, arc-en-ciel, coton (écrit par jeutrip::signaler).
inline std::array<float, 3>& trouvailles() { static std::array<float, 3> v{}; return v; }

struct Perception {
    enum Produit { Herbe = 0, Buvard = 1, Champignons = 2, Neon = 3, Datura = 4, NombreProduits = 5 };

    struct EchBille { float x = 0, y = 0, z = 0, r = 0, age = 0; bool valide = false; };

    id<MTLRenderPipelineState> passeHist = nil, passeImage = nil;
    id<MTLTexture> sortie = nil, hist[2]{nil, nil};
    NSUInteger largeur = 0, hauteur = 0;
    unsigned idx = 0, derniere = 0;

    float force = 0.f;
    float niveauLisse = 0.f;
    std::array<float, NombreProduits> poids{};
    std::array<int, NombreProduits> delire{};  // celui que chaque produit montre ; il ne change que hors de vue
    std::array<float, 3> trouve{};
    float echoAge[3]{-1.f, -1.f, -1.f};
    int echoSlot = 0;
    float derniereMesure = -1.f;
    float sansMesure = 0.f;
    float coeurPhase = 0.16f;
    float derniereHorloge = -1.f, dernierTemps = -1.f, dernierChemin = 0.f;
    std::array<EchBille, 48> piste{};
    int pisteTete = 0;

    void preparer(id<MTLDevice> gpu, id<MTLLibrary> lib) {
        if (![lib.functionNames containsObject:@"voileSommet"]) return; // RICOCHEY_TRIP_NUANCEURS=non
        auto faire = [&](NSString* nom) -> id<MTLRenderPipelineState> {
            auto d = [MTLRenderPipelineDescriptor new];
            d.vertexFunction = fonction(lib, @"voileSommet");
            d.fragmentFunction = fonction(lib, nom);
            if (!d.fragmentFunction) throw std::runtime_error(std::string("Fonction absente : ") + nom.UTF8String);
            d.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
            NSError* erreur = nil;
            auto p = [gpu newRenderPipelineStateWithDescriptor:d error:&erreur];
            if (!p) throw std::runtime_error(erreur ? erreur.localizedDescription.UTF8String : "Perception refusée");
            return p;
        };
        passeHist = faire(@"pc_historique");
        passeImage = faire(@"perceptionImage");
    }

    static int produitDepuis(trip::Genre g, int variante) {
        switch (g) {
            case trip::Genre::Dub: return Herbe;
            case trip::Genre::Prisme:
                if (variante == 2) return Champignons;
                if (variante == 3) return Neon;
                return Buvard;
            case trip::Genre::Enfer: return Datura;
            default: return -1;
        }
    }

    static int produitForceEnv() {
        static const int p = []() -> int {
            const char* env = std::getenv("TRIP_PERCEPTION_PRODUIT");
            if (!env || !*env) return -1;
            if (!std::strcmp(env, "herbe")) return Herbe;
            if (!std::strcmp(env, "buvard")) return Buvard;
            if (!std::strcmp(env, "champignons")) return Champignons;
            if (!std::strcmp(env, "neon")) return Neon;
            if (!std::strcmp(env, "datura")) return Datura;
            return -1;
        }();
        return p;
    }

    static float forceCible(const trip::Etat& e) {
        if (!enTrip(e)) return 0.f;
        if (e.phase == trip::Phase::Envol) return 1.f;
        if (e.phase == trip::Phase::Retour && e.avant == trip::Genre::Aucun) {
            const float r = std::clamp(e.retour, 0.f, 1.f);
            return 1.f - r * r * (3.f - 2.f * r);
        }
        if (e.phase != trip::Phase::Montee) return 0.f;
        const float n = e.niveau;
        if (n <= 0.f) return 0.f;
        if (n < 1.f) return 0.25f * n;
        if (n < 2.f) return 0.25f + 0.25f * (n - 1.f);
        if (n < 3.f) return 0.50f + 0.30f * (n - 2.f);
        if (n < 4.f) return 0.80f + 0.20f * (n - 3.f);
        return 1.f;
    }

    static bool projeter(const scene::Camera& c, float px, float py, float pz, float& u, float& v, float& zOut) {
        const float z = pz - c.oeil.z;
        zOut = z;
        if (z <= 2.f || c.projection.x <= 0.f || c.projection.y <= 0.f || c.monde.y <= 0.f) return false;
        const float echelle = c.projection.z / c.monde.y;
        const float aspect = c.projection.y / c.projection.x;
        u = 0.5f + 0.5f * (px - c.oeil.x) * echelle * aspect / z;
        v = 0.5f + 0.5f * (py - c.oeil.y) * echelle / z;
        return true;
    }

    id<MTLTexture> passer(id<MTLCommandBuffer> cmd, id<MTLTexture> scene, const scene::Camera& cam,
                          const Tampon& t, const trip::Etat& e, bool confort, float dt, unsigned image) {
        static const bool sans = std::getenv("TRIP_PERCEPTION") && !std::strcmp(std::getenv("TRIP_PERCEPTION"), "non");
        if (sans || !passeHist || !passeImage || !scene) return scene;
        if (!enTrip(e)) {
            force = 0.f;
            poids = {};
            derniere = image;
            return scene;
        }

        const bool neuf = !sortie || image != derniere + 1 || dt <= 0.f ||
                          e.horloge + 0.5f < derniereHorloge;
        derniere = image;
        const float dtf = std::clamp(dt, 0.f, 0.1f);
        const bool horlogeAvance = std::abs(e.horloge - derniereHorloge) > 1e-5f ||
                                   std::abs(e.temps - dernierTemps) > 1e-5f;
        const bool majHist = neuf || (horlogeAvance && !confort);

        // Cible des poids par produit.
        std::array<float, NombreProduits> cible{};
        const int forceEnv = produitForceEnv();
        if (forceEnv >= 0) {
            cible[forceEnv] = 1.f;
        } else {
            const int cur = produitDepuis(e.genre, e.variante);
            if (cur >= 0) cible[cur] = 1.f;
        }
        const float fCible = forceCible(e) * (t.rencontre[1] > 1.5f ? .15f : t.rencontre[1] > .5f ? .62f : 1.f); // devant un gardien, on doit le voir ; une salle d'arcade a sa propre image

        if (neuf) {
            force = fCible;
            niveauLisse = e.niveau;
            poids = {};
            if (forceEnv < 0 && e.avant != trip::Genre::Aucun && e.phase == trip::Phase::Montee) {
                const int pAvant = produitDepuis(e.avant, e.varianteAvant);
                const int pCur = produitDepuis(e.genre, e.variante);
                const float k = std::clamp(e.retour, 0.f, 1.f);
                const float s = k * k * (3.f - 2.f * k);
                if (pAvant >= 0) poids[pAvant] += 1.f - s;
                if (pCur >= 0) poids[pCur] += s;
            } else {
                poids = cible;
            }
            echoAge[0] = 0.28f; echoAge[1] = 0.96f; echoAge[2] = 1.62f; echoSlot = 0;
            derniereMesure = t.u.libre;
            sansMesure = 0.f;
            const float bpm = std::lerp(50.f, 80.f, std::clamp((e.niveau - 1.f) / 3.f, 0.f, 1.f));
            coeurPhase = std::fmod(std::max(0.f, e.horloge) * (bpm / 60.f), 1.f);
            piste = {}; pisteTete = 0;
        } else if (horlogeAvance) {
            // Force lissée sur ~0,8 s (tau = 0,27 s), croisement produits sur ~1,5 s (tau = 0,48 s).
            const float kForce = 1.f - std::exp(-dtf / 0.27f);
            const float kProd = 1.f - std::exp(-dtf / 0.48f);
            force += (fCible - force) * kForce;
            if (fCible == 0.f && force < 0.001f) force = 0.f;
            niveauLisse += (e.niveau - niveauLisse) * kForce;
            for (int i = 0; i < NombreProduits; ++i) {
                poids[i] += (cible[i] - poids[i]) * kProd;
                if (poids[i] < 0.0005f) poids[i] = 0.f;
            }
            // Cœur continu (phase intégrée) : 50 -> 80 bpm selon le niveau.
            const float bpm = std::lerp(50.f, 80.f, std::clamp((niveauLisse - 1.f) / 3.f, 0.f, 1.f));
            coeurPhase = std::fmod(coeurPhase + dtf * (bpm / 60.f), 1.f);
            // Échos dub lancés sur les contretemps (t.mesure).
            for (float& a : echoAge) if (a >= 0.f) { a += dtf; if (a > 2.05f) a = -1.f; }
            const float m = t.u.libre;
            const bool mesureBouge = std::abs(m - derniereMesure) > 1e-4f;
            if (mesureBouge) {
                sansMesure = 0.f;
                const bool contre = (derniereMesure < 0.5f && m >= 0.5f) || (m < derniereMesure - 0.5f);
                if (contre) { echoAge[echoSlot] = 0.f; echoSlot = (echoSlot + 1) % 3; }
                derniereMesure = m;
            } else {
                sansMesure += dtf;
                if (sansMesure >= 0.85f) {
                    sansMesure -= 0.85f;
                    echoAge[echoSlot] = 0.f; echoSlot = (echoSlot + 1) % 3;
                }
            }
        }

        // Le délire de ce trip, et de celui qu'on quitte : choisi avant que le produit se voie.
        {
            static const char* force_ = std::getenv("TRIP_PERCEPTION_DELIRE");
            const auto choisir = [&](int p, int d) { if (p >= 0 && (neuf || poids[p] < 0.02f)) delire[p] = force_ ? std::atoi(force_) : d; };
            if (e.avant != trip::Genre::Aucun) choisir(produitDepuis(e.avant, e.varianteAvant), e.delireAvant);
            choisir(forceEnv >= 0 ? forceEnv : produitDepuis(e.genre, e.variante), e.delire);
            for (size_t i = 0; i < 3; ++i) trouve[i] += (trouvailles()[i] - trouve[i]) * (neuf ? 1.f : 1.f - std::exp(-dtf / 0.22f));
        }

        // Si le poids total ou la force est nul, on ne lance aucune passe.
        float sommeW = 0.f;
        for (float w : poids) sommeW += w;
        if (force <= 0.0005f || sommeW <= 0.0005f) {
            derniereHorloge = e.horloge; dernierTemps = e.temps; dernierChemin = e.chemin;
            return scene;
        }

        // Piste de positions de la boule (pour traînées Buvard et fumée Herbe).
        const float dChemin = e.chemin - dernierChemin;
        if (!neuf && std::abs(dChemin) > 1.f) {
            for (auto& s : piste) if (s.valide) s.z -= dChemin;
        }
        if (majHist) {
            for (auto& s : piste) if (s.valide) { s.age += dtf; if (s.age > 0.80f) s.valide = false; }
            if (t.boule[3] > 0.f) {
                const auto& prev = piste[pisteTete];
                if (prev.valide && std::abs(t.boule[2] - prev.z) > 900.f) piste = {};
                pisteTete = (pisteTete + 1) % int(piste.size());
                piste[pisteTete] = {t.boule[0], t.boule[1], t.boule[2], t.boule[3], 0.f, true};
            }
        }
        derniereHorloge = e.horloge; dernierTemps = e.temps; dernierChemin = e.chemin;

        const NSUInteger w = scene.width, h = scene.height;
        if (!sortie || w != largeur || h != hauteur) {
            id<MTLDevice> gpu = cmd.device;
            auto faireTex = [&](NSUInteger tw, NSUInteger th) {
                auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
                                                                           width:std::max<NSUInteger>(1, tw)
                                                                          height:std::max<NSUInteger>(1, th)
                                                                       mipmapped:NO];
                d.storageMode = MTLStorageModePrivate;
                d.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
                return [gpu newTextureWithDescriptor:d];
            };
            sortie = faireTex(w, h);
            hist[0] = faireTex(w / 2, h / 2);
            hist[1] = faireTex(w / 2, h / 2);
            if (!sortie || !hist[0] || !hist[1]) throw std::runtime_error("Textures de perception indisponibles");
            largeur = w; hauteur = h; idx = 0;
        }

        PerceptionU u{};
        u.force = force;
        u.neuf = neuf ? 1.f : 0.f;
        u.confort = confort ? 1.f : 0.f;
        u.dt = dtf;
        for (int i = 0; i < 4; ++i) { u.poids0[i] = poids[i]; u.delires[i] = float(delire[i]); }
        u.extra[0] = float(delire[Datura]); for (int i = 0; i < 3; ++i) u.extra[i + 1] = trouve[i] < 0.004f ? 0.f : trouve[i];
        u.poids1[0] = poids[Datura];
        const float fCoeur = coeurPhase;
        u.poids1[1] = std::clamp(std::exp(-std::pow((fCoeur - 0.16f) / 0.065f, 2.f)) +
                                 0.65f * std::exp(-std::pow((fCoeur - 0.36f) / 0.075f, 2.f)), 0.f, 1.f);
        u.poids1[2] = niveauLisse;
        u.poids1[3] = majHist ? 1.f : 0.f;
        for (int i = 0; i < 3; ++i) u.echoAge[i] = echoAge[i];
        u.echoAge[3] = fCoeur;

        // 8 échantillons passés de la boule (de 0.06 à 0.62 s).
        constexpr float ages[8]{0.06f, 0.13f, 0.20f, 0.28f, 0.36f, 0.44f, 0.52f, 0.62f};
        for (int k = 0; k < 8; ++k) {
            const float cibleAge = ages[k];
            const EchBille* a = nullptr; const EchBille* b = nullptr;
            for (const auto& s : piste) {
                if (!s.valide) continue;
                if (s.age <= cibleAge && (!a || s.age > a->age)) a = &s;
                if (s.age >= cibleAge && (!b || s.age < b->age)) b = &s;
            }
            if (!a && !b) continue;
            float px, py, pz, pr, pa;
            if (a && b && b->age > a->age + 1e-4f) {
                const float g = (cibleAge - a->age) / (b->age - a->age);
                px = std::lerp(a->x, b->x, g); py = std::lerp(a->y, b->y, g); pz = std::lerp(a->z, b->z, g);
                pr = std::lerp(a->r, b->r, g); pa = cibleAge;
            } else {
                const auto* p = a ? a : b;
                if (std::abs(p->age - cibleAge) > 0.10f) continue;
                px = p->x; py = p->y; pz = p->z; pr = p->r; pa = p->age;
            }
            float bu, bv, bz;
            if (projeter(cam, px, py, pz, bu, bv, bz)) {
                const float radV = 0.5f * cam.projection.z / std::max(1.f, cam.monde.y) * pr / std::max(2.f, bz);
                u.trailUV[k][0] = bu; u.trailUV[k][1] = bv; u.trailUV[k][2] = radV; u.trailUV[k][3] = pa;
            }
        }

        // Chocs projetés : tour, rideau, fronts.
        for (int i = 0; i < 4; ++i) u.chocUV[i][2] = -1.f;
        int nc = 0;
        const auto ajouterChoc = [&](float x, float y, float z, float age, float sorte) {
            if (nc >= 4 || age < 0.f || age > 1.6f) return;
            float cu, cv, cz;
            if (!projeter(cam, x, y, z, cu, cv, cz)) { cu = 0.5f; cv = 0.5f; }
            u.chocUV[nc][0] = std::clamp(cu, -0.5f, 1.5f);
            u.chocUV[nc][1] = std::clamp(cv, -0.5f, 1.5f);
            u.chocUV[nc][2] = age;
            u.chocUV[nc][3] = sorte;
            ++nc;
        };
        if (t.tour[3] >= 0.f) ajouterChoc(t.tour[0], t.tour[1], t.tour[2], t.tour[3], 1.f);
        if (t.rideau[2] >= 0.f) ajouterChoc(t.choc[0], t.choc[1], t.rideau[0], t.rideau[2], 2.f);
        for (int i = 0; i < trip::kFronts; ++i) {
            const auto& fr = t.u.fronts[i];
            if (fr[3] >= 0.f) ajouterChoc(fr[0], fr[1], fr[2], fr[3] / trip::kVitesseOnde, 3.f);
        }

        const unsigned src = idx, dst = 1u - idx;
        if (majHist) idx = dst;

        // Passe 1 : historique / flou demi-taille.
        auto pH = [MTLRenderPassDescriptor renderPassDescriptor];
        pH.colorAttachments[0].texture = hist[dst];
        pH.colorAttachments[0].loadAction = MTLLoadActionDontCare;
        pH.colorAttachments[0].storeAction = MTLStoreActionStore;
        auto eH = [cmd renderCommandEncoderWithDescriptor:pH];
        [eH setRenderPipelineState:passeHist];
        [eH setFragmentBytes:&cam length:sizeof cam atIndex:0];
        [eH setFragmentBytes:&t length:sizeof t atIndex:1];
        [eH setFragmentBytes:&u length:sizeof u atIndex:2];
        [eH setFragmentTexture:scene atIndex:0];
        [eH setFragmentTexture:hist[src] atIndex:1];
        [eH drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [eH endEncoding];

        // Passe 2 : image transformée pleine taille.
        auto pI = [MTLRenderPassDescriptor renderPassDescriptor];
        pI.colorAttachments[0].texture = sortie;
        pI.colorAttachments[0].loadAction = MTLLoadActionDontCare;
        pI.colorAttachments[0].storeAction = MTLStoreActionStore;
        auto eI = [cmd renderCommandEncoderWithDescriptor:pI];
        [eI setRenderPipelineState:passeImage];
        [eI setFragmentBytes:&cam length:sizeof cam atIndex:0];
        [eI setFragmentBytes:&t length:sizeof t atIndex:1];
        [eI setFragmentBytes:&u length:sizeof u atIndex:2];
        [eI setFragmentTexture:scene atIndex:0];
        [eI setFragmentTexture:hist[dst] atIndex:1];
        [eI drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [eI endEncoding];

        return sortie;
    }
};

} // namespace imagetrip
