#pragma once
// C1 de recette uniquement. Le parcours et la pose de comparaison sont
// communs à Metal et à Direct3D. Aucune fenêtre, sauvegarde ou sortie audio.
int essaiVisions(const std::filesystem::path& log){
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal des visions indisponible");
    out<<std::unitbuf;
    const auto exiger=[](bool ok,const char* raison){
        if(!ok)throw std::runtime_error(raison);
    };
    constexpr unsigned w=1100,h=690;
    win::Moteur gpu(nullptr,true,ressources());
    exiger(gpu.warp(),"Le banc exige WARP");
    out<<"D3D_DRIVER_TYPE_WARP hors ecran 1100x690 sans Present ni mixage\n"
       <<renduvirages::identifierDXGI(gpu.peripheriqueQA(),false).ligne<<'\n';
    gpu.dimensionner(w,h);
    Partie decor{ERicocheyBareme::Ferro};
    decor.fenetre(w,h);
    visionsqa::decor(decor);
    using Type=ERicocheyPowerUpKind;
    using Cadrage=std::array<float,8>;
    std::optional<Cadrage> cadreDecor;
    std::set<std::string> photos;
    const auto paire=[&](const std::string& nom,int ms,const Partie& jeu,const fx::Effets& source,
                         bool confort,bool fixe){
        const auto trajectoire=jeu.trajectoireQA();
        const auto prefixe="Vision-"+nom+(fixe?"-Decor-":confort?"-Confort-":"-")+
            std::to_string(100000+ms).substr(1)+"-";
        std::optional<Cadrage> cadre;
        for(bool actif:{true,false}){
            // Le témoin conserve le choc, les particules et les autres effets du pas.
            auto effets=source;
            if(!actif){effets.arcade=0;effets.capsuleSon=Type::Other;}
            Partie::VueSasMobile suivi{};
            scene::Scene image;
            image.construire(jeu,w,h,false,confort,&effets,true,true,true,true,&suivi,false,true);
            const auto& p=image.vue.projection;
            const auto& v=image.vue.oeil;
            const Cadrage vue{v.x,v.y,v.z,v.w,p.x,p.y,p.z,p.w};
            exiger(!cadre||*cadre==vue,"Camera modifiee entre les deux prises");
            cadre=vue;
            if(fixe){
                exiger(!cadreDecor||*cadreDecor==vue,"Camera du decor non reproductible");
                cadreDecor=vue;
            }

            // Même chemin que le vol sans HUD ni musique audible. La phase
            // et les basses restent nulles, y compris pour les glyphes bleus.
            const auto lampe=effets.lumiere(confort);
            gpu.lumiere({lampe.position.x,lampe.position.y,lampe.position.z,lampe.position.w},
                        {lampe.teinte.x,lampe.teinte.y,lampe.teinte.z,lampe.teinte.w});
            auto volume=win::volumeCapsule(image,effets,confort);
            if(effets.capsuleActive()){
                if(effets.capsuleSon==Type::RealiteBleue)volume.glyphes={volume.dose.x,volume.dose.y,0.f,0.f};
                image.reflet.arcade.x=0.f;
                image.reflet.optique={};
            }
            const auto motif=oeilsas::construire(image,effets,confort);
            const auto optique=win::refraction(image,jeu,effets,confort,true);
            const bool attendue=actif&&!confort&&ms>0&&ms<14000;
            exiger((volume.dose.x>.001f)==attendue&&volume.dose.x==optique.profil.x,
                   "Dose du volume ou de la refraction inattendue");
            const auto capturer=[&](const char* variante){
                const auto fichier=prefixe+variante+".bmp";
                exiger(photos.insert(fichier).second,"Capture en double");
                gpu.rendre(image,true,true,false,false,false,true,volume,motif,optique);
                const auto pixels=gpu.couleurs(log.parent_path()/fichier);
                exiger(pixels>500,"Capture vide");
                out<<fichier<<" section="<<jeu.etat().Stage+1<<" tick="<<jeu.etat().Tick
                   <<" oeil="<<v.x<<','<<v.y<<','<<v.z<<" focale="<<p.z
                   <<" dose="<<volume.dose.x<<" temps="<<volume.dose.y<<" variante="<<volume.dose.z
                   <<" sas="<<volume.dose.w<<" reliefCoupe="<<volume.reglages.w
                   <<" refraction="<<optique.profil.x<<" traits="<<motif.nombre<<" pixels="<<pixels<<'\n';
            };
            capturer(actif?"active":"temoin");
            if(fixe&&actif){
                // Conserver toutes les passes et le signal de couleur, couper
                // uniquement le déplacement des sommets des solides.
                volume.reglages.w=1.f;
                capturer("plat");
            }
        }
        exiger(jeu.trajectoireQA()==trajectoire,"Trajectoire modifiee par une capture");
    };
    visionsqa::parcourir([&](const char* nom,int ms,const Partie& jeu,const fx::Effets& effets){
        paire(nom,ms,jeu,effets,false,false);
        if(ms!=3500)return;
        paire(nom,ms,jeu,effets,true,false);
        // Pose fixe distincte de la prise en vol, sans importer les particules
        // d'une autre section et sans activer de pouvoir dans la simulation.
        fx::Effets isoles;
        isoles.bonus(effets.capsuleSon);
        isoles.avancer(3.5f,false);
        paire(nom,ms,decor,isoles,false,true);
    });
    exiger(photos.size()==51,"Serie de captures incomplete");
    out<<"OK 51 captures WARP\n";
    return 0;
}
