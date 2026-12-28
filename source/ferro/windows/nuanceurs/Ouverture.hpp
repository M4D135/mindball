// Les mêmes triangles, cartes et clés de pose que sur Metal. Seuls deux lots
// résident sur la carte : le personnage et le lieu de la partie en cours.
#pragma once
#include "../rendu/FichiersDX.hpp"
#include "../../essai/trip/Plans.hpp"

namespace tripdx {
class Ouverture {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    using Vue = Ptr<ID3D11ShaderResourceView>;
    struct Lot {
        Vue sommets, classes, lumiere, relief;
        uint32_t nombre;
    };
    Lot acteur{}, fond{};
    Vue pose, sourcils, details, distances;
    Ptr<ID3D11SamplerState> filtre;
    PlanFilm cameras{};
    int lieu = -1;
    bool matin = false;

    static void exiger(HRESULT r, const char* quoi) {
        if (FAILED(r)) throw std::runtime_error(std::string("Plan Direct3D : ") + quoi + " (" + std::to_string(r) + ")");
    }
    static Vue tampon(ID3D11Device* gpu, const plans::Octets& octets, UINT pas) {
        D3D11_BUFFER_DESC d{};
        d.ByteWidth = UINT(octets.size());
        d.Usage = D3D11_USAGE_IMMUTABLE;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (pas != 1) {
            d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
            d.StructureByteStride = pas;
        }
        D3D11_SUBRESOURCE_DATA source{octets.data(), 0, 0};
        Ptr<ID3D11Buffer> b;
        exiger(gpu->CreateBuffer(&d, &source, &b), "sommets");
        D3D11_SHADER_RESOURCE_VIEW_DESC s{};
        s.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
        s.Format = pas == 1 ? DXGI_FORMAT_R8_UINT : DXGI_FORMAT_UNKNOWN;
        s.Buffer.NumElements = d.ByteWidth / pas;
        Vue v;
        exiger(gpu->CreateShaderResourceView(b.Get(), &s, &v), "lecture des sommets");
        return v;
    }
    void charger(ID3D11Device* gpu, FichiersDX& fichiers, const plans::Chemin& dossier, int scene,
                 plans::Eclairage eclairage) {
        if (scene == lieu && matin == eclairage.jour) return;
        auto lumiere = [&](const std::string& nom) {
            return fichiers.imagePlan(dossier / eclairage.lumiere(nom), true);
        };
        auto lot = [&](const std::string& nom) {
            const plans::Lot m(dossier, nom);
            return Lot{tampon(gpu, m.sommets, 32), tampon(gpu, m.classes, 1),
                       lumiere(nom),
                       fichiers.imagePlan(dossier / (nom + "-relief.png"), false), m.nombre};
        };
        if (!pose) {
            cameras = plans::cameras(dossier);
            acteur = lot("Proche");
            sourcils = fichiers.imagePlan(dossier / L"Sourcils.png", false, 512);
            pose = tampon(gpu, plans::lire(dossier / "Proche.pose", acteur.nombre * 16), 16);
        } else if (matin != eclairage.jour) {
            acteur.lumiere = lumiere("Proche");
        }
        details = fichiers.imagePlan(dossier / eclairage.details(scene), true);
        {
            const auto mm = plans::lire(dossier / eclairage.distance(scene), 2048 * 2048 * 2);
            D3D11_TEXTURE2D_DESC d{};
            d.Width = d.Height = 2048;
            d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1;
            d.Usage = D3D11_USAGE_IMMUTABLE;
            d.Format = DXGI_FORMAT_R16_UINT;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA source{mm.data(), 4096, 0};
            Ptr<ID3D11Texture2D> z;
            exiger(gpu->CreateTexture2D(&d, &source, &z), "profondeur des détails");
            exiger(gpu->CreateShaderResourceView(z.Get(), nullptr, distances.ReleaseAndGetAddressOf()), "lecture de la profondeur");
        }
        if (!filtre) {
            D3D11_SAMPLER_DESC s{};
            s.Filter = D3D11_FILTER_ANISOTROPIC;
            s.MaxAnisotropy = 4;
            s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
            s.ComparisonFunc = D3D11_COMPARISON_NEVER;
            s.MaxLOD = D3D11_FLOAT32_MAX;
            exiger(gpu->CreateSamplerState(&s, &filtre), "filtre");
        }
        if (lieu == scene)
            fond.lumiere = lumiere(plans::noms.at(scene));
        else
            fond = lot(plans::noms.at(scene));
        matin = eclairage.jour;
        lieu = scene;
    }

public:
    void liberer() {
        if (pose) *this = Ouverture{};
    }
    void dessiner(ID3D11Device* gpu, ID3D11DeviceContext* ctx, FichiersDX& fichiers, const plans::Chemin& dossier,
                  const trip::Etat& e, const imagetrip::Tampon& t, float format, const auto& uniformes) {
        charger(gpu, fichiers, dossier, e.scene, {imagetrip::matin(e)});
        auto film = plans::cadre(cameras, e, t, format);
        ctx->PSSetSamplers(0, 1, filtre.GetAddressOf());
        for (int i = 0; i < 2; ++i) {
            const auto& lot = i ? fond : acteur;
            film.jeu[0] = i && e.scene ? 2.f : float(i);
            uniformes(film);
            ID3D11ShaderResourceView* geometrie[]{lot.sommets.Get(), nullptr, lot.classes.Get(), pose.Get()};
            ID3D11ShaderResourceView* images[]{lot.lumiere.Get(), lot.relief.Get(), sourcils.Get(),
                                              details.Get(), distances.Get()};
            ctx->VSSetShaderResources(0, 4, geometrie);
            ctx->PSSetShaderResources(0, 5, images);
            ctx->Draw(lot.nombre, 0);
        }
        ID3D11ShaderResourceView* vide[4]{};
        ctx->VSSetShaderResources(0, 4, vide);
    }
};
} // namespace tripdx
