// --bande <fichier.wav> [salle] [secondes] [musique 0..1] [effets 0..1]
// Une partie du robot, mixée comme en jeu, sans haut-parleur.
static int bandeEssai(int n,char** a){
    const auto lire=[&](int i,double defaut){return n>i?std::atof(a[i]):defaut;};
    const unsigned salle=unsigned(lire(1,1))-1;
    const double duree=lire(2,20);
    Partie jeu{ERicocheyBareme::Ferro};
    if(!jeu.demarrerEssai(20261222u+salle,salle))return 3;
    const ui::Etat reglages{};
    son::detail::demarrer();
    son::volumes(float(lire(4,reglages.effets/100.)),float(lire(3,reglages.musique/100.)));
    son::ambiance(true,false,5);
    std::this_thread::sleep_for(std::chrono::seconds(4)); // premières mesures prêtes
    std::vector<float> pcm;std::array<float,800> bloc{};
    const auto debut=std::chrono::steady_clock::now();
    son::lancer();
    unsigned notes=0;
    for(int i=0;i<int(duree*120);++i){
        auto* m=jeu.essai();
        const auto phase=son::phaseMusicale();
        m->battement(phase.phaseTemps,phase.audible);
        const auto c=m->piloter(7,.18f);
        FRicocheyInputFrame in{};
        in.bPaddleAbsolute=true;in.PaddleX=c.x;in.PaddleY=c.y;in.bAdvance=c.avance!=0;in.bLaunch=c.lance!=0;
        jeu.pas(in);son::pas(jeu,false,true);
        for(const auto& e:m->evenements())notes+=e.genre==SemisNote;
        // Le fil de synthèse garde son rythme réel.
        std::this_thread::sleep_until(debut+std::chrono::microseconds(int64_t(i)*8334));
        son::detail::publierPhaseJouee(son::detail::melanger(bloc.data(),400));
        pcm.insert(pcm.end(),bloc.begin(),bloc.end());
    }
    son::detail::arreter();
    double pointe=0,somme=0;size_t plein=0;
    std::vector<int16_t> s(pcm.size());
    for(size_t i=0;i<pcm.size();++i){
        const float x=pcm[i];pointe=std::max(pointe,double(std::abs(x)));somme+=double(x)*x;plein+=std::abs(x)>=.999f;
        s[i]=int16_t(std::clamp(x,-1.f,1.f)*32767.f);
    }
    auto* f=std::fopen(a[0],"wb");
    if(!f)return 2;
    const uint32_t octets=uint32_t(s.size()*2),tete[]{0x46464952u,octets+36,0x45564157u,0x20746d66u,16,0x00020001u,48000,192000,0x00100004u,0x61746164u,octets};
    std::fwrite(tete,1,sizeof tete,f);std::fwrite(s.data(),2,s.size(),f);std::fclose(f);
    const auto& e=jeu.essai()->etat();
    std::printf("%.0f s, pointe %.2f, niveau moyen %.1f dB, %zu échantillons pleins, %u notes de vol, salle %u, score %llu\n",
        duree,pointe,20*std::log10(std::sqrt(somme/double(pcm.size()))+1e-9),plein,notes,e.salle+1,(unsigned long long)e.score);
    return 0;
}
