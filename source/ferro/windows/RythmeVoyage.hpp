#pragma once
// Le banc commun fournit les instants et les deux signaux. Le client de
// recette n'ouvre ni périphérique sonore, ni fenêtre, ni profil utilisateur.
int essaiRythme(const std::filesystem::path& log){
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal du rythme indisponible");
    out<<std::unitbuf;
    out.precision(12);
    const auto exiger=[](bool ok,const char* raison){
        if(!ok)throw std::runtime_error(raison);
    };
    constexpr unsigned w=1100,h=690;
    win::Moteur gpu(nullptr,true,ressources());
    exiger(gpu.warp(),"Le banc exige WARP");
    out<<"D3D_DRIVER_TYPE_WARP hors ecran 1100x690 sans Present ni sortie audio\n"
       <<renduvirages::identifierDXGI(gpu.peripheriqueQA(),false).ligne<<'\n';
    gpu.dimensionner(w,h);
    const auto poses=rythmeqa::serie();
    exiger(!poses.empty(),"Serie de poses vide");
    struct Cadrage {
        int section;
        int64 tick;
        double distance;
        std::array<float,8> camera;
        bool operator==(const Cadrage&)const=default;
    };
    std::map<std::string,Cadrage> cadrages;
    std::set<std::string> photos;
    for(const auto& pose:poses){
        const auto& nom=pose.nom;
        exiger(nom.starts_with("Rythme-")&&nom.size()>10&&nom[9]=='-'&&
               nom[7]>='0'&&nom[7]<='9'&&nom[8]>='0'&&nom[8]<='9',"Nom de pose inattendu");
        const auto vue=nom.substr(10);
        exiger(pose.confort?(vue=="confort"||vue=="neutre"):(vue=="avant"||vue=="apres"),
               "Variante incoherente avec le mode Confort");
        exiger(photos.insert(nom).second,"Pose de rythme en double");
        const auto& jeu=pose.jeu;
        const auto& effets=pose.effets;
        const auto trajectoire=jeu.trajectoireQA();
        Partie::VueSasMobile suivi{};
        scene::Scene cadre;
        cadre.construire(jeu,w,h,false,pose.confort,&effets,true,true,true,true,&suivi,false,true);
        cadre.reflet.rythme=pose.rythme;
        cadre.reflet.pulsation=pose.pulsation;
        const auto& v=cadre.vue.oeil;
        const auto& p=cadre.vue.projection;
        const Cadrage instant{jeu.etat().Stage,jeu.etat().Tick,jeu.etat().Travel,
                              {v.x,v.y,v.z,v.w,p.x,p.y,p.z,p.w}};
        const auto cle=nom.substr(0,9)+(pose.confort?"-Confort":"-Normal");
        const auto [it,ajoute]=cadrages.emplace(cle,instant);
        exiger(ajoute||it->second==instant,"Le tick, le secteur, la distance ou la camera a change");

        // Mêmes passes que Visions, sans HUD. Le seul changement de signaux
        // par rapport à cette recette vient des deux vecteurs de la pose.
        const auto lampe=effets.lumiere(pose.confort);
        gpu.lumiere({lampe.position.x,lampe.position.y,lampe.position.z,lampe.position.w},
                    {lampe.teinte.x,lampe.teinte.y,lampe.teinte.z,lampe.teinte.w});
        auto volume=win::volumeCapsule(cadre,effets,pose.confort);
        if(effets.capsuleActive()){
            if(effets.capsuleSon==ERicocheyPowerUpKind::RealiteBleue)
                volume.glyphes={volume.dose.x,volume.dose.y,0.f,0.f};
            cadre.reflet.arcade.x=0.f;
            cadre.reflet.optique={};
        }
        const auto motif=oeilsas::construire(cadre,effets,pose.confort);
        const auto optique=win::refraction(cadre,jeu,effets,pose.confort,true);
        gpu.rendre(cadre,true,true,false,false,false,true,volume,motif,optique);
        const auto pixels=gpu.couleurs(log.parent_path()/(nom+".bmp"));
        exiger(pixels>500,"Capture vide");
        exiger(jeu.trajectoireQA()==trajectoire,"Trajectoire modifiee par le rendu");
        const auto& r=pose.rythme;
        const auto& a=pose.pulsation;
        out<<nom<<".bmp section="<<instant.section+1<<" tick="<<instant.tick
           <<" distance="<<instant.distance<<" oeil="<<v.x<<','<<v.y<<','<<v.z<<','<<v.w
           <<" projection="<<p.x<<','<<p.y<<','<<p.z<<','<<p.w
           <<" rythme="<<r.x<<','<<r.y<<','<<r.z<<','<<r.w
           <<" pulsation="<<a.x<<','<<a.y<<','<<a.z<<','<<a.w
           <<" dose="<<volume.dose.x<<" variante="<<volume.dose.z<<" pixels="<<pixels<<'\n';
    }
    exiger(cadrages.size()*2==photos.size(),"Paire de captures incomplete");
    out<<"OK "<<photos.size()<<" captures WARP\n";
    return 0;
}
