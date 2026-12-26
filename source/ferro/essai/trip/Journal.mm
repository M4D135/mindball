// Ce que la vue du jeu dit au journal de séance. Inclus dans la vue du jeu (Mac.mm). Sans séance ouverte, rien ne se passe.
-(journal::Ecran)ecranJournal{
    using E=ui::Ecran;using J=journal::Ecran;
    if(etat.avertissement==avertissement::AvantDeJouer)return J::Lancement; // rien n'a commencé
    return etat.ecran==E::Jeu?J::Jeu:etat.ecran==E::Fin||etat.ecran==E::Victoire?J::Panneau:J::Pause;
}
-(std::shared_ptr<imagetrip::Suivi>)suiviDuJournal{return suiviTrip;}
-(BOOL)confortDuJournal{return etat.confort;}
// À chaque image, avant les pas du jeu : ce que l'écran et la carte ont répondu depuis la dernière fois. periode : celle que
// l'image souple a retenue ; un retard est jugé par la même règle qu'elle (suivreCadence).
-(void)journalImages:(const std::vector<imagetrip::Suivi::Affichee>&)affichees periode:(double)periode{
    auto* c=journal::carnet();
    if(!c||!partie.enTrip())return;
    const double t=CACurrentMediaTime();
    auto& s=c->s;
    s.situation(t,[self ecranJournal],entreeTrip);
    s.reglages(t,etat.confort,etat.pleineDefinition,soupleTrip.marche(),soupleTrip.changements(),self.bounds.size.width,self.bounds.size.height,
        (self.window.styleMask&NSWindowStyleMaskFullScreen)!=0);
    s.tete.periode=periode;
    if(s.tete.image.empty()&&ciblesTrip.haut.largeur)s.tete.image=journal::fr("%lu x %lu pixels",ciblesTrip.haut.largeur,ciblesTrip.haut.hauteur);
    const bool enJeu=etat.ecran==ui::Ecran::Jeu&&!basculePleinEcran;
    for(const auto& i:affichees){
        const bool tard=i.ecart>1.5*periode;
        s.image(i.t,i.ecart,i.carte,enJeu,tard,tard&&i.travail<=.75*periode);
    }
    unsigned perdues;{const std::lock_guard g(suiviTrip->verrou);perdues=suiviTrip->pannes.total();}
    s.perdues(t,perdues);
}
// Après chaque pas du jeu : il lit, il ne change rien.
-(void)journalPas{
    auto* c=journal::carnet();
    if(!c)return;
    const double t=CACurrentMediaTime();
    auto& ch=c->s.chemin;
    const double temps=partie.jeuTrip().temps; // le temps de la partie, qui s'arrête en pause
    bool pris=false;
    for(const auto& x:partie.jeuTrip().signaux)switch(x.sorte){
        case jeutrip::Signal::Objet:c->s.objet(t,x.genre,x.niveau);pris=true;break;
        case jeutrip::Signal::Coup:c->s.renvoi(t,x.genre,x.niveau);ch.boule(temps,false);break;
        case jeutrip::Signal::Rate:c->s.rate(t,x.genre,x.niveau);ch.boule(temps,true);break;
        case jeutrip::Signal::Anneau:c->s.anneau(t,x.genre,x.niveau,x.change);break;
        default:break;
    }
    if(pris)ch.objetPris(temps); // après les boules de ce pas : on attend la suivante
    if(!trip::horsJeu(trip::courant()))c->s.allure(partie.etat().Speed);
    c->s.pas(t,trip::courant());
    const auto& b=partie.jeuTrip().bilan;
    ch.murs=b.toursMur;ch.obstacles=b.toursObstacle;ch.sortiesArene=b.sortiesArene;ch.casses=b.casses;ch.metres=b.metres;
    { // les anneaux manqués n'ont pas de signal : on les compte d'après le bilan
        static unsigned manquesVus=0;
        if(b.anneauxManques<manquesVus)manquesVus=b.anneauxManques;
        while(manquesVus<b.anneauxManques){++manquesVus;c->s.anneauManque(t,int(trip::courant().genre),trip::courant().niveau);}
    }
    const auto phase=trip::courant().phase;
    if(partie.etat().Speed>1.&&phase!=trip::Phase::Envol&&phase!=trip::Phase::Retour)ch.mouvement+=FRicocheySimulation::FixedDeltaSeconds;
    ch.section=std::max<unsigned long long>(ch.section,partie.sectionTripAtteinte());
}
// Pause, premier plan perdu : noté et écrit tout de suite, au cas où plus rien ne se dessinerait.
-(void)journalArret{
    auto* c=journal::carnet();
    if(!c)return;
    c->s.situation(CACurrentMediaTime(),[self ecranJournal],entreeTrip);
    c->ecrire(false);
}
