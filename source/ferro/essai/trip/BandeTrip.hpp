// --bande <fichier.wav> <scénario> <secondes> [musique 0..1] [effets 0..1]
// Une partie du robot, mixée comme en jeu, sans haut-parleur ni image.
static int bandeTrip(int n,char** a){
    const auto lire=[&](int i,double defaut){return n>i?std::atof(a[i]):defaut;};
    const int scenario=jeutrip::scenario(n>1?a[1]:"libre");
    if(scenario<0){std::fprintf(stderr,"Scénario inconnu : prisme, dub, enfer, libre ou rates.\n");return 2;}
    const double duree=lire(2,60);
    Partie jeu{ERicocheyBareme::Ferro};
    if(!jeu.demarrerTrip())return 3;
    if(!std::getenv("TRIP_OUVERTURE"))trip::recommencer(trip::courant()); // sans l'ouverture, sauf si on la demande
    if(scenario==jeutrip::RobotDub)jeu.appelerObjetTrip(trip::Genre::Dub);
    const ui::Etat reglages{};
    son::detail::demarrer();
    son::volumes(float(lire(4,reglages.effets/100.)),float(lire(3,reglages.musique/100.)));
    son::ambiance(true,false,5);
    std::this_thread::sleep_for(std::chrono::seconds(4)); // premières mesures prêtes
    std::vector<float> pcm;std::array<float,800> bloc{};
    const auto debut=std::chrono::steady_clock::now();
    son::lancer();
    son::tripOuverture(trip::dureeSon(trip::courant()));
    son::tripDureeFin(trip::kChoc*trip::kFin);
    const int pas=int(duree*120);
    // Journal : chaque changement d'état du trip, à la seconde du fichier.
    int genreVu=-1,phaseVue=-1,avantVu=-1;float niveauVu=-1,palierVu=-1;
    for(int i=0;i<pas;++i){
        if(jeu.perdu())jeu.rejouer();
        {auto in=jeu.piloteTrip(scenario);jeutrip::secouer(in,double(i)/120.);jeu.pas(in);}
        son::pas(jeu,false,true);
        jeutrip::sonner(jeu.jeuTrip());
        if(const auto& e=trip::courant();int(e.genre)!=genreVu||int(e.phase)!=phaseVue||e.niveau!=niveauVu||e.palier!=palierVu||int(e.avant)!=avantVu){
            constexpr const char* genres[]{"sobre","Prisme","Dub","Enfer"};
            constexpr const char* phases[]{"sobre","montée","envol","atterrissage","pénombre","fin"};
            genreVu=int(e.genre);phaseVue=int(e.phase);niveauVu=e.niveau;palierVu=e.palier;avantVu=int(e.avant);
            std::printf("journal %6.2f s : %s, niveau %.1f, palier %.0f, %s%s%s\n",i/120.,genres[genreVu&3],double(niveauVu),double(palierVu),
                phases[std::clamp(phaseVue,0,5)],avantVu>0?", quitte ":"",avantVu>0?genres[avantVu&3]:"");
        }
        if(i%2==0){
            // Comme la vue du jeu, une fois par image.
            son::ambiance(true,false,jeu.etat().Lives);
            if(const int atelier=jeu.stage().Theme.AtelierMusical;atelier>=0)son::infini(atelier);
        }
        // Le fil de synthèse garde son rythme réel.
        std::this_thread::sleep_until(debut+std::chrono::microseconds(int64_t(i)*8334));
        son::detail::publierPhaseJouee(son::detail::melanger(bloc.data(),400));
        pcm.insert(pcm.end(),bloc.begin(),bloc.end());
    }
    son::detail::arreter();
    double pointe=0,somme=0;size_t plein=0,suite=0,plusLongSilence=0;
    std::vector<int16_t> s(pcm.size());
    for(size_t i=0;i<pcm.size();++i){
        const float x=pcm[i];pointe=std::max(pointe,double(std::abs(x)));somme+=double(x)*x;plein+=std::abs(x)>=.999f;
        s[i]=int16_t(std::clamp(x,-1.f,1.f)*32767.f);
        // Jamais de silence : plus longue plage sous -60 dB, en échantillons stéréo.
        if(std::abs(x)<.001f){++suite;plusLongSilence=std::max(plusLongSilence,suite);}else suite=0;
    }
    auto* f=std::fopen(a[0],"wb");
    if(!f)return 2;
    const uint32_t octets=uint32_t(s.size()*2),tete[]{0x46464952u,octets+36,0x45564157u,0x20746d66u,16,0x00020001u,48000,192000,0x00100004u,0x61746164u,octets};
    std::fwrite(tete,1,sizeof tete,f);std::fwrite(s.data(),2,s.size(),f);std::fclose(f);
    jeutrip::imprimerBilan(jeu.jeuTrip(),scenario,duree,0,0.);
    std::printf("bande %s : %.0f s, pointe %.2f, niveau moyen %.1f dB, %zu échantillons pleins, plus long silence %.2f s\n",
        jeutrip::nomScenario(scenario),duree,pointe,20*std::log10(std::sqrt(somme/double(std::max<size_t>(1,pcm.size())))+1e-9),
        plein,double(plusLongSilence)/96000.);
    return 0;
}
// --bilan <scénario> <secondes> : la partie seule, sans image ni son, aussi vite
// que possible. Pour vérifier de longues durées (dix minutes et plus).
static int bilanTrip(int n,char** a){
    const int scenario=jeutrip::scenario(n>0?a[0]:"libre");
    if(scenario<0){std::fprintf(stderr,"Scénario inconnu : prisme, dub, enfer, libre ou rates.\n");return 2;}
    const double duree=n>1?std::atof(a[1]):600;
    const double trace=std::getenv("TRIP_TRACE")?std::atof(std::getenv("TRIP_TRACE")):0.;
    Partie jeu{ERicocheyBareme::Ferro};
    if(!jeu.demarrerTrip())return 3;
    if(!std::getenv("TRIP_OUVERTURE"))trip::recommencer(trip::courant()); // sans l'ouverture, sauf si on la demande
    if(scenario==jeutrip::RobotDub)jeu.appelerObjetTrip(trip::Genre::Dub);
    const auto debut=std::chrono::steady_clock::now();
    double distance=0;int sections=0,ancienne=jeu.etat().Stage;
    for(int i=0;i<int(duree*120);++i){
        if(jeu.perdu())jeu.rejouer();
        const double avant=jeu.etat().Travel;
        {auto in=jeu.piloteTrip(scenario);jeutrip::secouer(in,double(i)/120.);jeu.pas(in);}
        jeutrip::sonner(jeu.jeuTrip());
        // TRIP_TRACE=<secondes> : quand la boule tarde plus que cela, où elle est, toutes les deux secondes.
        if(trace>0.&&jeu.jeuTrip().sansBoule>trace&&i%240==0){
            const auto& e=jeu.etat();
            std::printf("trace %7.1f s : sans boule depuis %.1f s, boule à %.0f cm (côté %+.2f %+.2f, vitesse %+.0f, côté %+.3f %+.3f), vitre %+.2f %+.2f, "
                "avance %.0f cm/s, trajet %.0f sur %.0f, section %d, cloisons %d, collée %d, service %d\n",i/120.,double(jeu.jeuTrip().sansBoule),
                double(e.BallDepth),e.Ball.X,e.Ball.Y,double(e.BallDepthVelocity),e.BallVelocity.X,e.BallVelocity.Y,e.Paddle.X,e.Paddle.Y,
                double(e.Speed),e.Travel,double(jeu.stage().Span),e.Stage,int(jeu.stage().Gates.Num()),int(e.bBallStuck),int(e.bServiceDiffere));
            for(const auto& g:jeu.stage().Gates)std::printf("        cloison à %.0f cm, épaisseur %.0f, %d ouverture(s)\n",double(g.Z),double(g.Thickness),int(g.Holes.Num()));
        }
        if(jeu.etat().Stage!=ancienne){++sections;ancienne=jeu.etat().Stage;}
        else distance+=jeu.etat().Travel-avant;
    }
    const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-debut).count();
    jeutrip::imprimerBilan(jeu.jeuTrip(),scenario,duree,0,0.);
    std::printf("parcours %s : %d sections franchies, %.0f m, calcul %.0f ms\n",jeutrip::nomScenario(scenario),sections,distance/100.,ms);
    return 0;
}
