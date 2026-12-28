// Un automate de compétition. Carénage en céramique, visière fumée,
// deux optiques sur cardan et une paire de turbines en laiton.
static float carte(float3 p, thread const RcCtx& c, thread int& id) {
    const float h=c.calme?0.f:3.f*sin(c.age*2.7f);
    float3 q=float3(abs(p.x),p.y-h,p.z);
    const float3 a=q+float3(0,40,0);
    float d=rc_boite(a,float3(103,87,75),52.f);id=1;
    const float3 b=a-float3(0,8,-47);
    float f=rc_boite(b,float3(94,41,43),32.f);
    if(f<d){d=f;id=2;}
    const float3 oeil=b-float3(40,2,-40);
    f=rc_cylindreZ(oeil,24.f,6.f,3.f);
    if(f<d){d=f;id=3;}
    f=rc_toreZ(oeil+float3(0,0,6),18.f,2.4f);
    if(f<d){d=f;id=4;}
    const float2 vue=clamp(c.boule.xy/float2(53,45),float2(-6),float2(6));
    f=rc_sphere(oeil-float3(sign(p.x)*vue.x,vue.y,-6),8.5f);
    if(f<d){d=f;id=5;}
    float3 g=a-float3(104,3,-4);
    f=rc_cylindreY(g.yxz,48.f,17.f,6.f);
    if(f<d){d=f;id=3;}
    f=rc_toreY(g.yxz-float3(0,16,0),35.f,5.f);
    if(f<d){d=f;id=4;}
    f=rc_capsule(g,float3(12,-5,0),float3(26,-97,26),4.f);
    if(f<d){d=f;id=3;}
    f=rc_sphere(g-float3(26,-97,26),8.f);
    if(f<d){d=f;id=5;}
    f=rc_boite(a-float3(0,56,-61),float3(46,17,13),9.f);
    if(f<d){d=f;id=6;}
    f=rc_cylindreY(q-float3(0,48,1),44.f,38.f,5.f);
    if(f<d){d=f;id=3;}
    float3 epaule=q-float3(116,90,9);
    epaule.xy=rc_tour(epaule.xy,.26f);
    f=rc_boite(epaule,float3(64,39,58),24.f);
    if(f<d){d=f;id=1;}
    f=rc_boite(epaule+float3(0,2,53),float3(46,12,10),8.f);
    if(f<d){d=f;id=2;}
    f=rc_boite(q-float3(0,117,6),float3(85,39,60),22.f);
    if(f<d){d=f;id=3;}
    const float3 rotor=q-float3(0,113,-53);
    f=rc_toreZ(rotor,30.f,7.f);
    if(f<d){d=f;id=4;}
    f=rc_cylindreZ(rotor,21.f,10.f,5.f);
    if(f<d){d=f;id=5;}
    return d*.92f;
}
static void matiere(float3 p,float3 n,int id,thread const RcCtx& c,thread RcMat& m){
    const float3 cuivre=float3(.94f,.38f,.085f);
    const float3 led=mix(float3(1,.15f,.03f),float3(.025f,.94f,1.f),smoothstep(.15f,.60f,c.vie));
    const float3 reflet=reflect(normalize(float3(p.xy,1020.f)),n);
    const float lune=pow(saturate(1.f-abs(reflet.y+.43f+.16f*reflet.x)),16.f);
    m.brillant=.88f;m.metal=.44f;m.peau=0.f;m.lueur=.04f;
    m.couleur=float3(.78f,.87f,.95f);
    if(id==1){
        const float x=abs(p.x);
        if((x>21.f&&x<28.f&&p.y<0.f)||(x>123.f&&x<136.f&&p.y>45.f))m.couleur=cuivre;
    }else if(id==2){
        m.couleur=float3(.017f,.027f,.069f)+float3(.18f,.39f,.55f)*lune;
        if(p.y>37.f&&abs(p.x)>81.f){m.couleur=led;m.lueur=.55f;}
    }else if(id==3){
        m.couleur=float3(.12f,.18f,.22f)+lune*.22f;m.metal=.95f;
    }else if(id==4){
        m.couleur=cuivre+lune*.29f;m.metal=.87f;m.lueur=.27f;
    }else if(id==5){
        m.couleur=led;m.lueur=1.6f;m.metal=.1f;
    }else{
        m.couleur=mix(float3(.018f,.021f,.034f),cuivre,smoothstep(.22f,.8f,cos(p.x*.62f)));
    }
}
