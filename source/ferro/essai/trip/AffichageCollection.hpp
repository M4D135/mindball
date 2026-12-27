// Le carnet : tout ce qu'on peut trouver, en six pages. Ce qui manque reste un point d'interrogation ; un clin d'œil caché donne un indice.
// Ouvert depuis la pause ou la fin de partie. Inclus dans Menu.mm par AffichageTrip.hpp.
#ifndef TRIP_TOILE_PORTABLE
inline std::string minusculesTrip(const char* s){ // « L'ŒIL LENT » s'écrit « L'œil lent » : plus étroit, plus doux
    auto m=CFStringCreateMutable(nullptr,0);auto src=CFStringCreateWithCString(nullptr,s,kCFStringEncodingUTF8);CFStringAppend(m,src);CFRelease(src);
    CFStringLowercase(m,nullptr);
    if(CFStringGetLength(m)>0){auto tete=CFStringCreateMutable(nullptr,0);const UniChar u=CFStringGetCharacterAtIndex(m,0);CFStringAppendCharacters(tete,&u,1);CFStringUppercase(tete,nullptr);CFStringReplace(m,CFRangeMake(0,1),tete);CFRelease(tete);}
    char b[160]="";CFStringGetCString(m,b,sizeof b,kCFStringEncodingUTF8);CFRelease(m);return b;
}
#endif
template<class Hit>
void ecranCarnet(FDrawCanvas& c,bool portrait,float w,float h,Hit hit){
    const auto& l=jeutrip::livre();const auto q=size_t(traduction("0","1","2")[0]-'0');
    const FLinearColor accent=BaliseUI,doux(.60f,.70f,.80f,1),eteint(.50f,.60f,.72f,.62f);
    c.Box(0,0,w,h,{.0028f,.0036f,.0075f,1});
    struct Ligne{std::string nom;bool la;std::string indice;int produit=-1;};
    struct Page{const char* titre;std::vector<Ligne> lignes;};
    std::array<Page,6> p{};
    // L'ordre des fiches et les bits du carnet restent ceux des sauvegardes.
    const auto rencontres=[&](Page& g,int debut,int n,unsigned masque){
        for(int i=0;i<n;++i)if(rencontre::fiche(debut+i))
            g.lignes.push_back({std::to_string(g.lignes.size()+1),bool(masque>>i&1u),{}});
    };
    p[0].titre=traduction("LIEUX","PLACES","LUGARES");
    // Au premier lieu visité, le carnet révèle l'objet qui y mène. Les autres cases restent masquées.
    struct Etiquette{const char* nom;FLinearColor couleur;};
    const Etiquette produits[]{
        {traduction("Buvard","Blotter","Secante"),{.95f,.35f,.85f,1}},
        {traduction("Champignons","Mushrooms","Hongos"),{.98f,.58f,.14f,1}},
        {traduction("Cristal néon","Neon crystal","Cristal de neón"),{.15f,.96f,.86f,1}},
        {traduction("Weed · Dub","Weed · Dub","Hierba · Dub"),{.38f,.90f,.28f,1}},
        {traduction("Datura · Bad trip","Datura · Bad trip","Datura · Mal viaje"),{.83f,.43f,.98f,1}}
    };
    unsigned connus=0;
    for(int genre=1;genre<4;++genre)for(int v=0;v<trip::kTableaux[genre];++v){
        const int produit=int(trip::produit(trip::Genre(genre),v));
        const bool vu=nuit::decouvert(l,genre,v);
        if(vu)connus|=1u<<produit;
        p[0].lignes.push_back({std::to_string(p[0].lignes.size()+1),vu,{},produit});
    }
    p[1].titre=traduction("GARDIENS","GUARDIANS","GUARDIANES");
    rencontres(p[1],0,rencontre::kPremiereSalle,l.gardiens);rencontres(p[1],18,1,l.gardiens>>18);
    p[2].titre=traduction("TROUVAILLES","FINDS","HALLAZGOS");
    for(int i=0;i<bonus::kLoots;++i)p[2].lignes.push_back({minusculesTrip(bonus::kFichesLoots[i].nom.nom[q]),bool(l.loots>>i&1u),{}});
    p[3].titre=traduction("CHARMES","CHARMS","AMULETOS");
    for(int i=0;i<bonus::kCharmes;++i)p[3].lignes.push_back({minusculesTrip(bonus::kNomsCharmes[i].nom[q]),bool(l.charmes>>i&1u),{}});
    p[4].titre=traduction("ARCADE","ARCADE","ARCADE");
    rencontres(p[4],rencontre::kPremiereSalle,rencontre::kSalles,l.salles);
    p[5].titre=traduction("CLINS D'ŒIL","SECRETS","GUIÑOS");
    static const char* const indices[secret::kSecrets][3]={{"une table à secouer","a table you shake","una mesa para sacudir"},{"les vieilles consoles","the old consoles","las viejas consolas"},
        {"Dub · 7/8","Dub · 7/8","Dub · 7/8"},{"un bloc invisible","a block you can't see","un bloque invisible"},{"dix fois au milieu","ten times dead center","diez veces en el centro"},{"ne bouge plus","stop moving","no te muevas"}};
    for(int i=0;i<secret::kSecrets;++i)p[5].lignes.push_back({minusculesTrip(secret::kNoms[i].nom[q]),bool(l.secrets>>i&1u),indices[i][q]});
    // L'en-tête : combien, et le bouton pour revenir.
    const int k=nuit::nombreCarnet(l);const float marge=portrait?20.f:34.f,L=w-2*marge;
    c.Text(marge,portrait?23.f:18.f,traduction("Le carnet","Notebook","El cuaderno"),portrait?27:28,Ink,true);
    const auto dit=FString::Printf("%d/%d",k,nuit::kCarnet);
    c.Text(marge+(portrait?0.f:200.f),portrait?76.f:29.f,dit.c_str(),portrait?13:14,doux,true);
    const float bw=portrait?L:116.f;
    boutonUI(c,hit,portrait?marge:w-marge-bw,portrait?h-70.f:20.f,bw,portrait?44.f:32.f,traduction("Retour","Back","Volver"),accent,portrait?15:13,Action::Avertissement,avertissement::Fermer,true);
    const float yb=portrait?100.f:62.f;c.capsule(marge,yb,L,4,{1,1,1,.12f});if(k)c.capsule(marge,yb,std::max(6.f,L*float(k)/float(nuit::kCarnet)),4,accent);
    // Six colonnes couchées, ou deux colonnes de trois debout.
    const float pas=portrait?17.4f:20.2f,col=portrait?(L+14.f)*.5f:L/6.f,haut=portrait?118.f:78.f;
    const std::array<int,6> ordre=portrait?std::array<int,6>{0,1,2,3,4,5}:std::array<int,6>{0,1,2,3,4,5};
    float y0=haut,hauteurGauche=0.f;
    for(int i=0;i<6;++i){
        const auto& g=p[size_t(ordre[size_t(i)])];const float x=marge+float(portrait?i%2:i)*col;
        int la=0;for(const auto& e:g.lignes)la+=e.la;
        c.Text(x,y0,g.titre,portrait?10.5f:10.f,accent,true);
        const auto n=FString::Printf("%d/%d",la,int(g.lignes.size()));
        c.Text(x+col-(portrait?52.f:42.f),y0,n,portrait?10.5f:10.f,la==int(g.lignes.size())?accent:doux,true);
        float y=y0+(portrait?19.f:21.f);
        int precedent=-1;
        for(const auto& e:g.lignes){
            if(e.produit>=0&&e.produit!=precedent&&(connus>>e.produit&1u)){
                const auto& etiquette=produits[e.produit];
                c.capsule(x,y+5,9,2,etiquette.couleur);
                c.Text(x+15,y,etiquette.nom,portrait?9.5f:9.f,etiquette.couleur,true);
                y+=portrait?14.f:16.f;
            }
            precedent=e.produit;
            if(e.la)DrawChromeOrb(c,x+4.5f,y+7.f,4.f,true);
            else c.capsule(x+2.5f,y+5.f,4.f,4.f,eteint);
            c.Text(x+15,y,e.la?e.nom.c_str():e.indice.empty()?"?":e.indice.c_str(),portrait?11.f:9.6f,e.la?Ink:eteint,e.la);
            y+=pas;
        }
        if(portrait&&i%2==0)hauteurGauche=y;
        if(portrait&&i%2)y0=std::max(hauteurGauche,y)+13.f;
    }
}
