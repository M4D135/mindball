#pragma once
// Inclus dans Fenetre.cpp, dans le seul client QA du candidat.
// Rejouer les entrées de la Démo dans Application, sans ouvrir de fenêtre,
// de sortie sonore ou de profil. Les poses communes servent de références,
// jamais de points de téléportation de l'application.
int essaiDemoContinue(const std::filesystem::path& log){
#if defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal demo indisponible");
    out<<std::unitbuf;
    out.precision(12);
    const auto exiger=[](bool ok,const char* raison){
        if(!ok)throw std::runtime_error(raison);
    };
    const auto poses=demoqa::serie();
    exiger(!poses.empty(),"Aucune pose de demonstration");
    auto app=std::make_unique<Application>(std::filesystem::path{});
    auto& a=*app;
    a.w=1100;a.h=690;
    a.rendu=std::make_unique<win::Moteur>(nullptr,true,ressources());
    auto& gpu=*a.rendu;
    exiger(gpu.warp(),"La demonstration de recette exige WARP");
    out<<"D3D_DRIVER_TYPE_WARP hors ecran 1100x690 sans Present ni sortie audio\n"
       <<renduvirages::identifierDXGI(gpu.peripheriqueQA(),false).ligne<<'\n';
    a.commencerDemo();
    exiger(a.presentation&&a.actif&&!a.fenetre,"Demarrage de la demo");
    std::set<std::string> noms;
    int prises=0;
    const auto avancer=[&]{
        exiger(a.pas()&&!a.entree.bGodMode&&a.entree.TravelLimit<0.,"Vol de demonstration interrompu ou force");
        bool collecte=false;
        for(const auto& evenement:a.jeu.evenements())if(evenement.Type==ERicocheySimEvent::PowerUp){
            ++prises;
            collecte=true;
        }
        return collecte;
    };
    unsigned temoins=0;
    for(const auto& pose:poses){
        const auto& nom=pose.nom;
        exiger(nom.starts_with("Demo-")&&nom.find_first_not_of(
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_")==std::string::npos
            &&noms.insert(nom).second,"Nom de vue incorrect");
        const auto tick=pose.jeu.etat().Tick;
        exiger(tick>a.jeu.etat().Tick&&tick<120*Partie::secondesPresentation,"Ordre des prises");
        bool collecte=false;
        while(a.jeu.etat().Tick<tick){
            collecte=avancer();
            exiger(a.presentation,"Retour premature au titre");
        }
        const auto& e=a.jeu.etat();
        const auto trace=a.jeu.trajectoireQA();
        const auto& plan=a.realisateurDemo.plan;
        const bool exterieur=bool(plan);
        exiger(trace==pose.jeu.trajectoireQA()&&e.Tick==tick&&plan.genre==pose.plan.genre&&
               a.effets.doseCapsule(false)==pose.effets.doseCapsule(false),"Ecart du pilote ou du realisateur");
        a.dessiner(0.f,true,false);
        const auto appels=gpu.dessinsNavetteQA();
        const auto& v=a.cadre.vue.oeil;
        const auto& p=a.cadre.vue.projection;
        const auto& r=a.cadre.reflet;
        const auto ancre=realisationdemo::positionNavette(a.jeu);
        const auto marge=float(e.Travel)-ancre-gpu.nezVaisseauDemo();
        const bool turbo=a.cockpit.turboTraceQA();
        exiger(turbo==pose.boost&&a.cockpit.octets(),"Voyant cockpit incoherent");
        exiger(appels==(exterieur?unsigned(navetter01::Nombre):0u)&&(!exterieur||marge>30.f),
               "Navette absente, repetee ou visible en cockpit");
        int sol=-1;
        for(const auto& d:a.cadre.objets){
            if(d.secteur==0&&int(d.pose.centre.w)==int(scene::Sol)){
                sol=int(d.pose.ouvertures[0].rotation.w);
                break;
            }
        }
        const auto pixels=gpu.couleurs(log.parent_path()/(nom+".bmp"));
        exiger(pixels>500,"Capture de demo vide");
        out<<nom<<".bmp section="<<e.Stage+1<<" tick="<<tick<<" distance="<<e.Travel
           <<" oeil="<<(exterieur?plan.oeil.x:v.x)<<','<<(exterieur?plan.oeil.y:v.y)
           <<','<<(exterieur?plan.oeil.z:v.z)<<",0 projection="<<p.x<<','<<p.y<<','
           <<(exterieur?plan.focale:p.z)<<','<<p.w<<" plan="<<int(plan.genre)
           <<" navette="<<appels<<" marge="<<marge<<" objets="<<a.cadre.objets.size()
           <<" sol="<<sol<<" commande="<<a.entree.bBoost<<" boost="<<a.jeu.boost()
           <<" turbo="<<turbo<<" vitesse="<<e.Speed<<" score="<<e.Score<<" vies="<<e.Lives
           <<" collecte="<<collecte<<" prises="<<prises<<" dose="<<a.effets.doseCapsule(false)<<" type="<<int(a.effets.capsuleSon)
           <<" onde="<<r.onde.x<<','<<r.onde.y<<','<<r.onde.z<<','<<r.onde.w
           <<" ondeBis="<<r.ondeBis.x<<','<<r.ondeBis.y<<','<<r.ondeBis.z<<','<<r.ondeBis.w
           <<" pixels="<<pixels<<'\n';

        // Tous les témoins réemploient le même pas. Aucun appel à pas()
        // entre la vue du jeu et le retrait d'une seule couche visuelle.
        const auto temoin=[&](std::string type){
            const auto fichier="Temoin-"+nom+"-"+type+".bmp";
            exiger(gpu.couleurs(log.parent_path()/fichier)>500,"Temoin vide");
            out<<fichier<<" origine="<<nom<<".bmp test="<<type<<" tick="<<tick<<'\n';
            ++temoins;
        };
        if(nom.starts_with("Demo-03-")||nom.starts_with("Demo-08-")||nom.starts_with("Demo-11-")){
            exiger(exterieur&&gpu.rendreExterieurDemo(a.cadre,plan,ancre,true,false,true)
                &&gpu.dessinsNavetteQA()==0,"Echec du temoin sans navette");
            temoin("navette");
        }else{
            if(nom.starts_with("Demo-05-")||nom.starts_with("Demo-06-")||nom.starts_with("Demo-07-")){
                exiger(!exterieur&&(r.onde.w>.02f||r.ondeBis.w>.02f),"Front absent");
                const auto sauvegarde=a.effets.fronts;
                a.effets.fronts={};
                a.dessiner(0.f,true,false);
                temoin("onde");
                a.effets.fronts=sauvegarde;
            }
            if(nom.starts_with("Demo-16-")){
                exiger(!exterieur&&a.effets.doseCapsule(false)>.25f,"Capsule absente");
                const auto sauvegarde=a.effets;
                a.effets.arcade=0.f;
                a.effets.visionRamassee=false;
                a.dessiner(0.f,true,false);
                temoin("capsule");
                a.effets=sauvegarde;
            }
            if(nom.starts_with("Demo-00-")){
                exiger(!exterieur&&turbo,"Aucun turbo au cockpit");
                const auto commande=a.entree.bBoost;
                a.entree.bBoost=false;
                a.dessiner(0.f,true,false);
                exiger(!a.cockpit.turboTraceQA(),"Temoin du voyant toujours allume");
                temoin("turbo");
                a.entree.bBoost=commande;
            }
        }
        exiger(trace==a.jeu.trajectoireQA()&&a.jeu.etat().Tick==tick,"Rendu intrusif");
    }
    for(auto restant=120*Partie::secondesPresentation-a.jeu.etat().Tick;restant>0;--restant)avancer();
    exiger(!a.presentation&&!a.actif&&!a.rendu&&a.jeu.etat().Tick==120*Partie::secondesPresentation
           &&!a.jeu.perdu()&&prises>=2,"Retour au titre ou ramassages manquants");
    out<<"FIN tick="<<a.jeu.etat().Tick<<" prises="<<prises<<" retourTitre=1\n";
    out<<"OK "<<noms.size()<<" captures WARP "<<temoins<<" temoins\n";
    return 0;
#else
    throw std::runtime_error("Realisation de demo indisponible");
#endif
}
