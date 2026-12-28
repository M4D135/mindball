// Variante sans SDK installé : préparer le paquet avec le compilateur SM5 de
// Windows et les mêmes options que le jeu. La liste vient de preparer.py.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "CacheDX.hpp"
#include <iostream>
#include <sstream>
#include <vector>

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    using namespace tripdx::cache_dx;
    using Microsoft::WRL::ComPtr;
    if (argc != 2) {
        std::cerr << "Usage : Preparer.exe liste.txt (depuis HLSL)\n";
        return 2;
    }
    std::ifstream liste(argv[1]);
    std::string ligne;
    unsigned recompiles = 0, total = 0;
    try {
        while (std::getline(liste, ligne)) {
            std::istringstream champs(ligne);
            std::string attendu, source, entree, profil;
            UINT options = 0;
            if (!(champs >> attendu >> source >> entree >> profil >> options)) return 3;
            const fs::path fichier(source);
            if (fichier.is_absolute() || fichier.has_root_name() || fichier.extension() != ".hlsl" ||
                source.find("..") != std::string::npos || fichier.stem() != entree) return 4;
            std::vector<std::string> cles, valeurs;
            std::string cle, valeur;
            while (champs >> cle) {
                if (!(champs >> valeur)) return 5;
                cles.push_back("TRIP_" + cle);
                valeurs.push_back(valeur);
            }
            Empreinte e;
            e.texte("Trip SM5 1");
            const UINT flags2 = 0;
            e.ajouter(&options, sizeof options);
            e.ajouter(&flags2, sizeof flags2);
            e.texte(entree.c_str());
            e.texte(profil.c_str());
            std::vector<D3D_SHADER_MACRO> macros;
            for (size_t i = 0; i < cles.size(); ++i) {
                e.texte(cles[i].c_str());
                e.texte(valeurs[i].c_str());
                macros.push_back({cles[i].c_str(), valeurs[i].c_str()});
            }
            macros.push_back({nullptr, nullptr});
            e.texte(nullptr);
            e.fichier(fichier);
            auto id = e.fin();
            if (attendu + ".dxbc" != nomProgramme(id)) {
                std::cerr << "Source ou liste modifiee : " << source << '\n';
                return 6;
            }
            const auto dest = fichier.parent_path() / "Prepares" / nomProgramme(id);
            ++total;
            ComPtr<ID3DBlob> code, erreurs;
            if (lire(dest, id, &code)) continue;
            const auto debut = GetTickCount64();
            auto r = D3DCompileFromFile(fichier.c_str(), macros.data(), nullptr, entree.c_str(),
                                        profil.c_str(), options, flags2, &code, &erreurs);
            if (FAILED(r)) {
                std::cerr << source << " : " << std::hex << r << '\n';
                if (erreurs) std::cerr.write(static_cast<const char*>(erreurs->GetBufferPointer()),
                                             erreurs->GetBufferSize());
                return 7;
            }
            ecrire(dest, id, code.Get());
            ComPtr<ID3DBlob> relu;
            if (!lire(dest, id, &relu) || relu->GetBufferSize() != code->GetBufferSize() ||
                std::memcmp(code->GetBufferPointer(), relu->GetBufferPointer(), code->GetBufferSize())) return 8;
            ++recompiles;
            std::cout << source << ' ' << attendu << ' ' << code->GetBufferSize() << " octets "
                      << (GetTickCount64() - debut) << " ms" << std::endl;
        }
    } catch (const Indisponible&) {
        std::cerr << "Lecture ou calcul d'empreinte indisponible\n";
        return 9;
    }
    if (!liste.eof() || !total) return 10;
    std::cout << total << " programmes, " << recompiles << " compiles" << std::endl;
    return 0;
}
