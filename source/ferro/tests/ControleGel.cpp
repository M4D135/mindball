#define NOMINMAX
#include "../windows/JournalGel.hpp"

// Uniquement dans le banc de CI. Jamais de retard ni d'arrêt brutal dans le jeu.
int main(){
    using namespace win::gel;
    Journal journal;
    if(!journal.ouvrir(std::filesystem::current_path()))return 1;
    for(auto etape:{Phase::pompe,Phase::message,Phase::simulation,Phase::rendu,Phase::resize,Phase::disque}){
        Zone etat(etape);
        Sleep(350);
    }
    // La phase parente ne doit pas hériter des 2,1 s de ses sous-appels.
    if(actif->ms()-(actif->phase.load()>>8)>100)return 2;
    Zone simulationBlocage(Phase::present);
    Sleep(600);
    // Quitter ce processus de test sans dérouler la pile du journal.
    // Les observations du dernier appel inachevé doivent être lisibles.
    ExitProcess(0);
}
