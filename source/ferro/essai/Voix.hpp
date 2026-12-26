// Voix des cristaux de l'essai, incluse dans Son.cpp. Verre frappé : quelques
// partiels de barre libre, accordés sur l'accord de la mesure en cours.
struct NoteVerre { int degre=0; float pan=0,depart=0,force=1; };
struct Carillon {
    enum Genre : uint8_t { Rien, Pousse, Casse, Vol, Porte };
    uint8_t genre=Rien,nombre=0;
    std::array<NoteVerre,12> notes{};
    float force=1,pan=0;
    uint32 graine=1;
    void ajouter(NoteVerre n){if(nombre<notes.size())notes[nombre++]=n;}
};

inline void fondreCarillon(Tampon& t,const Carillon& c,int mesure){
    constexpr float f0=float(detail::frequence);
    static thread_local std::vector<float> g,d;
    float fin=.10f;
    for(int i=0;i<c.nombre;++i)fin=std::max(fin,c.notes[i].depart);
    const int duree=int((fin+(c.genre==Carillon::Porte?1.9f:c.genre==Carillon::Vol?.80f:.95f))*f0);
    g.assign(size_t(duree),0.f);d.assign(size_t(duree),0.f);
    const int accord=Synth::ChordForBar(mesure);
    uint32 s=c.graine?c.graine:0x9d2cu;
    const auto alea=[&]{s^=s<<13;s^=s>>17;s^=s<<5;return float(s>>8)*(1.f/16777216.f);};
    // Une partielle amortie : récurrence du second ordre, sans sinus par échantillon.
    const auto partielle=[&](float hz,float amplitude,float chute,float depart,float pan){
        if(hz<30.f||hz>.42f*f0||amplitude<1e-4f)return;
        const float w=2.f*3.14159265f*hz/f0,r=std::exp(-6.91f/(chute*f0));
        const float a1=2.f*r*std::cos(w),a2=-r*r;
        const int debut=int(depart*f0),n=std::min(duree-debut,int(chute*f0));
        const float gg=std::sqrt(.5f*(1.f-pan))*amplitude,gd=std::sqrt(.5f*(1.f+pan))*amplitude;
        float y1=0,y2=-std::sin(w)/r;
        y1=0;
        for(int i=0;i<n;++i){
            const float y=a1*y1+a2*y2;y2=y1;y1=y;
            const float attaque=std::min(1.f,float(i)*(1.f/62.f));
            g[size_t(debut+i)]+=y*gg*attaque;d[size_t(debut+i)]+=y*gd*attaque;
        }
    };
    const float longueur=c.genre==Carillon::Porte?2.6f:c.genre==Carillon::Vol?1.05f:1.f;
    for(int i=0;i<c.nombre;++i){
        const auto& n=c.notes[i];
        const int degre=std::clamp(n.degre,0,15);
        const float hz=Synth::ChordToneHz(accord,ERicocheyChordTone(degre%4),540.f)*std::exp2(float(degre/4)-1.f);
        const float v=c.force*n.force,aigu=std::sqrt(std::min(1.f,520.f/hz));
        partielle(hz,.150f*v,.62f*longueur*aigu,n.depart,n.pan);
        partielle(hz*1.0031f,.085f*v,.58f*longueur*aigu,n.depart,-n.pan*.6f);
        partielle(hz*2.756f,.060f*v,.26f*longueur*aigu,n.depart,n.pan);
        partielle(hz*5.404f,.028f*v,.12f*longueur,n.depart,n.pan*.5f);
        partielle(hz*8.933f,.012f*v,.05f,n.depart,n.pan);
    }
    if(c.genre==Carillon::Casse){
        // Le verre cède : claquement bref, pluie d'éclats, souffle grave.
        const int grains=26+int(34.f*std::clamp(c.force,0.f,1.f));
        for(int i=0;i<grains;++i){
            const float u=alea(),t0=.18f*u*u+.004f*alea();
            const float hz=2300.f+6800.f*alea()*alea();
            partielle(hz,.052f*c.force*(1.f-.62f*u)*(.35f+alea()),.010f+.055f*alea(),t0,std::clamp(c.pan+1.5f*(alea()-.5f),-1.f,1.f));
        }
        float bas=0;
        for(int i=0;i<int(.22f*f0)&&i<duree;++i){
            const float u=float(i)/f0;
            bas+=2.f*3.14159265f*(58.f+74.f*std::exp(-u*26.f))/f0;
            const float x=.33f*c.force*std::sin(bas)*std::exp(-u*15.f)*std::min(1.f,float(i)/40.f);
            const float claque=u<.012f?(alea()-.5f)*.42f*c.force*(1.f-u/.012f):0.f;
            g[size_t(i)]+=x+claque*(1.f-.4f*c.pan);d[size_t(i)]+=x+claque*(1.f+.4f*c.pan);
        }
    }
    t.pcm.SetNumUninitialized(duree*2);
    const auto douce=[](float x){return x/(1.f+.35f*std::abs(x));};
    for(int i=0;i<duree;++i){
        const float queue=std::min(1.f,float(duree-i)/900.f);
        t.pcm[2*i]=int16(std::clamp(douce(g[size_t(i)])*queue,-.98f,.98f)*32767.f);
        t.pcm[2*i+1]=int16(std::clamp(douce(d[size_t(i)])*queue,-.98f,.98f)*32767.f);
    }
    t.pas=1;t.canaux=2;
}

// Une hauteur par case : les rangées montent, les colonnes déplacent le son.
inline NoteVerre noteCase(const SemisEvenement& e,float depart,float force){
    static constexpr int marche[6]{0,1,2,3,2,1};
    const int x=std::clamp(int(e.cellule[0]),0,5),y=std::clamp(int(e.cellule[1]),0,2);
    return {(2-y)*4+marche[x],std::clamp((float(x)-2.5f)/2.5f*.8f,-.8f,.8f),depart,force};
}
template<class Envoi> void carillonner(const essai::Moteur& m,uint32 tick,Envoi envoi){
    Carillon pousse,casse,vol,porte;
    pousse.genre=Carillon::Pousse;casse.genre=Carillon::Casse;vol.genre=Carillon::Vol;porte.genre=Carillon::Porte;
    unsigned brisees=0;
    for(const auto& e:m.evenements())switch(e.genre){
        case SemisPousse:pousse.ajouter(noteCase(e,float(e.n)*.052f,.80f));break;
        case SemisEclat:
            ++brisees;
            if(casse.nombre<9)casse.ajouter(noteCase(e,.012f+float(e.n)*.038f,1.f));
            break;
        case SemisCasse:casse.force=std::min(1.15f,.62f+.055f*float(e.n));casse.pan=std::clamp(e.p[0]/440.f,-.8f,.8f);break;
        case SemisNote:vol.ajouter(noteCase(e,0,e.n?1.f:.62f));break;
        case SemisPorte:
            for(int k=0;k<9;++k)porte.ajouter({k,float(k%2?1:-1)*.12f*float(k%5),float(k)*.045f,1.f-.05f*float(k)});
            break;
        default:break;
    }
    pousse.force=.85f;porte.force=1.05f;
    // Un accord plein sature moins vite que ses notes.
    if(vol.nombre)vol.force=1.05f/std::sqrt(float(vol.nombre));
    if(pousse.nombre)envoi(pousse);
    if(brisees||casse.nombre)envoi(casse);
    if(vol.nombre)envoi(vol);
    if(porte.nombre)envoi(porte);
    (void)tick;
}
