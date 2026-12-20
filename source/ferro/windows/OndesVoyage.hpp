#pragma once
// Inclus uniquement par le candidat C1. Aucun profil, fenêtre ou son.
int essaiOndes(const std::filesystem::path& log){
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal des ondes indisponible");
    out<<std::unitbuf;
    const auto exiger=[](bool ok,const char* raison){
        if(!ok)throw std::runtime_error(raison);
    };
    constexpr unsigned w=1100,h=690;
    win::Moteur gpu(nullptr,true,ressources());
    exiger(gpu.warp(),"Le banc exige WARP");
    out<<"D3D_DRIVER_TYPE_WARP hors ecran 1100x690 sans Present\n"
       <<renduvirages::identifierDXGI(gpu.peripheriqueQA(),false).ligne<<'\n';
    gpu.dimensionner(w,h);
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(w,h);
    exiger(jeu.demarrerVoyage(),"Voyage indisponible");
    fx::Effets trace;
    unsigned photos=0;
    const auto mesurer=[&](std::string_view cible,fx::V source){
        const auto avant=jeu.sauvegardeVoyage();
        const auto& fronts=trace.fronts;
        const auto neuf=std::find_if(fronts.begin(),fronts.end(),[&](const auto& f){
            return f.age==0.f&&std::abs(source.x-f.origine.x)<.01f&&
                   std::abs(source.y-f.origine.y)<.01f&&std::abs(source.z-f.origine.z)<.01f;
        });
        exiger(neuf!=fronts.end(),"Aucun front neuf issu du contact");
        const auto indice=neuf-fronts.begin();
        out<<cible<<" section="<<jeu.etat().Stage+1<<" tick="<<jeu.etat().Tick
           <<" source="<<source.x<<','<<source.y<<','<<source.z<<" front="<<indice<<'\n';
        for(const int ms:{0,60,140,260,450,1000,1200}){
            for(const bool confort:{false,true}){
                if(confort&&ms!=260)continue;
                // Même état à chaque prise. Supprimer le front plus ancien des
                // deux images, conserver particules, éclairage, bille et caméra.
                auto effets=trace;
                effets.fronts[1-indice]={};
                effets.avancer(ms*.001f,confort);
                const auto lampe=effets.lumiere(confort);
                gpu.lumiere({lampe.position.x,lampe.position.y,lampe.position.z,lampe.position.w},
                            {lampe.teinte.x,lampe.teinte.y,lampe.teinte.z,lampe.teinte.w});
                const auto prefixe="Onde-"+std::string(cible)+"-"+
                    (confort?"Confort-":"")+std::to_string(ms+10000).substr(1)+"-";
                const auto capturer=[&](const scene::Scene& image,const char* suffixe,bool relief){
                    const auto nom=prefixe+suffixe+".bmp";
                    gpu.rendre(image,relief,true,false,false);
                    const auto pixels=gpu.couleurs(log.parent_path()/nom);
                    exiger(pixels>500,"Capture vide");
                    out<<nom<<" pixels="<<pixels<<" oeil="<<image.vue.oeil.x<<','
                       <<image.vue.oeil.y<<','<<image.vue.oeil.z<<'\n';
                    ++photos;
                };
                for(const bool actif:{true,false}){
                    if(!actif)effets.fronts={};
                    Partie::VueSasMobile suivi{};
                    scene::Scene image;
                    image.construire(jeu,w,h,false,confort,&effets,true,true,true,true,&suivi,false,true);
                    const bool attendue=actif&&!confort&&ms<1200;
                    const auto& signal=indice?image.reflet.ondeBis:image.reflet.onde;
                    exiger((signal.w>0.f)==attendue&&(indice?image.reflet.onde:image.reflet.ondeBis).w==0.f,
                           "Front absent, residuel ou duplique");
                    if(actif&&(ms==0||confort)){
                        const auto& v=image.vue;
                        const auto d=v.oeil.w>0.f?optiquevirage::relatif(v,source.x,source.z):
                            optiquevirage::XZ{source.x-v.oeil.x,source.z-v.oeil.z};
                        exiger(d.z>2.f,"Contact derriere la camera");
                        const float echelle=h*.5f*v.projection.z/(v.monde.y*d.z);
                        out<<"Projection "<<cible<<(confort?" Confort ":" Normal ")
                           <<w*.5f+d.x*echelle<<' '<<h*.5f+(source.y-v.oeil.y)*echelle<<'\n';
                    }
                    capturer(image,actif?"active":"temoin",true);
                    if(cible!="Mur"&&(ms==60||ms==140)){
                        // Même commande de couleur, aucun déplacement géométrique.
                        capturer(image,actif?"plat":"plat-temoin",false);
                        if(actif&&cible=="Obstacle"){
                            // Isoler la visibilité de la cible dans cette seule copie de la scène.
                            const auto& b=jeu.stage().Obstacles[0];
                            const auto objet=std::find_if(image.objets.begin(),image.objets.end(),[&](const auto& o){
                                return o.secteur==0&&int(o.pose.centre.w)==scene::Obstacle&&
                                    std::abs(o.pose.centre.z-(b.Z+b.Depth*.5f))<.01f&&o.pose.teinte.w>.01f;
                            });
                            exiger(objet!=image.objets.end(),"Obstacle touche absent de la scene");
                            image.objets.erase(objet);
                            capturer(image,"sans-obstacle",true);
                        }
                    }
                }
            }
        }
        exiger(jeu.sauvegardeVoyage()==avant,"Progression modifiee par une capture");
    };
    bool mur=false,porte=false,bloc=false;
    for(int k=0;k<3441&&!jeu.perdu();++k){
        auto in=jeu.pilote();in.bBoost=false;in.bAdvance=true;
        if(jeu.etat().bBallStuck){in.bAdvance=false;in.bLaunch=true;}
        // Viser la face avant du premier obstacle en S2 par la raquette.
        if(jeu.etat().Tick>=1960&&jeu.etat().Tick<1980){in.PaddleX=-.81f;in.PaddleY=-.06f;}
        const auto secteur=jeu.etat().Stage;
        jeu.pas(in);trace.pas(jeu,{.4f,.82f,1,1},false);
        if(secteur!=jeu.etat().Stage)continue;
        if(secteur==0&&jeu.etat().Tick==339){
            for(const auto& e:jeu.evenements())if(e.Type==ERicocheySimEvent::WallBounce&&e.Aux){
                mesurer("Mur",fx::Effets::impactParoi(e,jeu.etat().Travel,jeu.monde()));
                mur=true;break;
            }
        }
        if(secteur==1&&jeu.etat().Tick==3145&&jeu.impactPorte()==0){
            const auto& g=jeu.stage().Gates[0];
            for(const auto& c:jeu.contactsVisuels())if(c.genre==ContactVisuel::Porte){
                exiger(g.Holes.Num()>0&&std::abs(c.surface-g.Z)<.1,"Contact hors porte percee");
                mesurer("Porte",fx::Effets::impactDecor(jeu,c));
                porte=true;break;
            }
        }
        if(secteur==1&&jeu.etat().Tick==3441&&jeu.impactObstacle()==0&&!jeu.casse(0)){
            const auto& b=jeu.stage().Obstacles[0];
            const auto centre=FRicocheyLevelPack::EffectiveObstacleCenter(b,jeu.temps(),jeu.monde());
            for(const auto& c:jeu.contactsVisuels())if(c.genre==ContactVisuel::Obstacle){
                const auto q=fx::Effets::impactDecor(jeu,c);
                exiger(std::abs(q.z-b.Z)<.1f&&std::abs(q.x-centre.X)<=b.Width*.5f&&
                       std::abs(q.y-centre.Y)<=b.Height*.5f,"Contact hors face avant");
                mesurer("Obstacle",q);bloc=true;break;
            }
        }
    }
    exiger(mur&&porte&&bloc&&photos==58,"Parcours ou captures des trois impacts incomplets");
    out<<"OK 58 captures WARP\n";
    return 0;
}
