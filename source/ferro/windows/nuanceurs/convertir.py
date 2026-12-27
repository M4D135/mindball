#!/usr/bin/env python3
"""Construit les entrées Direct3D 11 depuis les sources Metal de Trip.

Ce traducteur porte le dialecte du jeu, pas tout Metal. Un fichier indépendant
par programme permet une compilation à la demande sans préprocesseur à bord.
"""
from pathlib import Path
import argparse
import json
import re
import shutil
import subprocess
import tempfile

FERRO = Path(__file__).resolve().parents[2]
TRIP = FERRO / 'essai/trip'
LIEUX = [
    ('PrismeRecif','prisme1'), ('PrismeChampignons','prisme2'), ('PrismeNeon','prisme3'),
    ('DubPlage','dub0'), ('DubMontagne','dub1'), ('DubKingston','dub2'),
    ('EnferMesse','enfer1'), ('EnferDatura','enfer2')
]


def sources():
    def lire(p):
        return (TRIP / (p + '.metal')).read_text(encoding='utf-8')
    lieux = ['#define LIEU_' + n.upper() + ' 1' for _, n in LIEUX]
    jeu = [lire(p) for p in ['Trip', '../../moteur/Jeu', 'Prisme', 'Dub', 'Enfer']]
    for p, n in LIEUX:
        jeu.append(lire(p).replace(n[:-1]+'B', n))
    jeu.extend(lire(p) for p in ['Astral', 'Murs', 'Objets', 'Voile', 'Ouverture', 'Perception'])
    yield '', '\n'.join(lieux + jeu)
    yield '', lire('../../moteur/Composition') + '\n' + lire('Garde')
    yield '', lire('../Semis')
    rc = lire('Rencontres')
    for p in sorted((TRIP / 'rencontres').glob('*.metal')):
        yield 'rencontres/'+p.stem+'/', rc.replace('// LA RENCONTRE', p.read_text(encoding='utf-8'))


def pretraiter(s):
    # Même sélection de macros que NuanceursTrip.hpp. Seul le préprocesseur
    # standard est utilisé, aucun en-tête ou SDK Apple n'est nécessaire.
    s = '#define RICOCHEY_TRIP 1\n' + s.replace('#include <metal_stdlib>', '').replace('using namespace metal;', '')
    pp = shutil.which('clang') or shutil.which('cpp')
    if pp:
        s = subprocess.run([pp, '-x','c++','-P','-E','-undef','-'], input=s.encode(), stdout=subprocess.PIPE, check=True).stdout.decode()
    elif shutil.which('cl'):
        with tempfile.TemporaryDirectory() as d:
            src = Path(d)/'trip.cpp'
            src.write_text(s,encoding='utf-8')
            s = subprocess.run(['cl','/nologo','/utf-8','/Zc:preprocessor','/EP',str(src)], stdout=subprocess.PIPE, check=True).stdout.decode()
    else:
        raise RuntimeError('Le préprocesseur de clang, cpp ou cl est nécessaire.')
    s = re.sub(r'namespace lieu_\w+\s*\{[^{}]*\}|lieu_\w+::','',s)
    s = re.sub(r'enum\s*\{([^}]*)\};', lambda m:'static const int '+','.join(n.strip()+'='+str(i) for i,n in enumerate(m[1].split(',')))+';',s)
    return s


def fin(s, debut):
    ouvre = s[debut]
    ferme = {'(':')','{':'}','[':']'}[ouvre]
    niveau = 1
    for i in range(debut+1, len(s)):
        if s[i] == ouvre:
            niveau += 1
        if s[i] == ferme:
            niveau -= 1
            if not niveau:
                return i
    raise ValueError(s[debut:debut+100])


def arguments(s):
    debut = niveau = 0
    for i,c in enumerate(s):
        if c in '([{':
            niveau += 1
        if c in ')]}':
            niveau -= 1
        if not niveau and c == ',':
            yield s[debut:i].strip()
            debut = i+1
    yield s[debut:].strip()


def appels(s, motif, convertir):
    recherche = re.compile(motif + r'\s*\(')
    morceaux, i = [],0
    while True:
        m = recherche.search(s,i)
        if not m:
            return ''.join(morceaux) + s[i:]
        j = fin(s,m.end()-1)
        contenu = appels(s[m.end():j],motif,convertir)
        morceaux += [s[i:m.start()], convertir(m,list(arguments(contenu)))]
        i = j+1


def extraire(s):
    """Sépare déclarations, fonctions d'aide et points d'entrée GPU."""
    declarations, fonctions, entrees = [],{},{}
    i = 0
    while i < len(s):
        m = re.search('[;{]',s[i:])
        if not m:
            break
        j = i + m.start()
        tete = s[i:j].strip()
        if s[j]==';':
            if not re.match(r'^(?:inline |static )?\w+\s+\w+\s*\(',tete) and tete:
                declarations.append(tete+';')
            i = j+1
            continue
        if '=' in tete.split('(')[0] or tete.startswith('struct '):
            k = fin(s,j)
            while j<k:
                j=k
                k=s.index(';',j)
                if '{' in s[j:k]:
                    k=fin(s,s.index('{',j))
                else:
                    break
            declarations.append(s[i:k+1].strip())
            i=k+1
            continue
        k = fin(s,j)
        bloc = s[i:k+1].strip()
        sig = re.fullmatch(r'(?:(vertex|fragment|kernel|static|inline)\s+)?(\w+)\s+(\w+)\s*\((.*)\)',tete,re.S)
        if not sig:
            raise ValueError(tete[:200])
        nom = sig[3]
        if sig[1] in ('vertex','fragment','kernel'):
            entrees[nom] = (sig[1],sig[2],sig[4],s[j+1:k])
        else:
            fonctions.setdefault(nom,[]).append(bloc)
        i = k+1
    return declarations,fonctions,entrees


def utiles(fonctions, corps):
    # Les fonctions appelées précèdent leur appelant. Ne pas mettre chaque
    # monde dans chaque passe : l'ouverture et l'étalonnage sont indépendants.
    deja = set()
    def visiter(s):
        for nom in re.findall(r'\b(\w+)\s*\(',s):
            if nom not in fonctions or nom in deja:
                continue
            deja.add(nom)
            for bloc in fonctions[nom]:
                yield from visiter(bloc)
                yield bloc
    return '\n'.join(visiter(corps))


def sorties(s):
    if '[[' not in s or not s.startswith('struct '):
        return s
    typ, contenu = s.split('{',1)
    champs = []
    n = 0
    for ligne in contenu.split('}')[0].strip().split(';'):
        if not ligne.strip():
            continue
        t, noms = ligne.strip().split(None,1)
        for nom in noms.split(','):
            sem = ''
            if '[[position' in nom:
                sem = 'SV_Position'
            elif '[[color(' in nom:
                sem = 'SV_Target' + re.search(r'color\((\d+)\)',nom)[1]
            elif '[[depth' in nom:
                sem = 'SV_DepthGreaterEqual' if 'greater' in nom else 'SV_Depth'
            else:
                sem = 'TEXCOORD'+str(n)
                n+=1
            prefixe = 'nointerpolation ' if '[[flat' in nom else ''
            champs.append(prefixe+t+' '+nom.split('[[')[0].strip()+' : '+sem+';')
    return typ+'{ '+' '.join(champs)+' };'


def lambdas(s):
    # Les quelques captures C++ du dessin des rencontres sont explicites.
    captures = {
        'h': ('float','float2 q,float2 p'), 'v': ('float','float2 p'),
        'eclairer': ('float','float3 n,RcMat m'), 'eclat': ('float','float3 n,float3 oeil,float rugueux,RcMat m'),
        'tourner': ('float3','float3 axe,float co,float si'),
        'feutre': ('float',''), 'lampe': ('float','float t'),
        'pierre': ('float3','RcCtx c'), 'bois': ('float3','RcCtx c'),
    }
    prefixe=[]
    while True:
        m=re.search(r'const auto (\w+)\s*=\s*\[&\]\s*\(([^)]*)\)\s*(\{[^}]+\});',s)
        if not m:
            return '\n'.join(prefixe+[s])
        n,args,corps=m.groups()
        typeRetour,cap=captures[n]
        params = ','+cap if cap else ''
        noms = ','+','.join(a.split()[-1] for a in cap.split(',')) if cap else ''
        prefixe.append(f'{typeRetour} dx_{n}({args}{params}){corps}')
        s=s[:m.start()]+appels(s[m.end():],r'\b'+n,lambda m,a:'dx_'+n+'('+','.join(a)+noms+')')


# Les constructeurs Metal énumèrent les colonnes, ceux de HLSL les lignes.
# On conserve la représentation transposée pour que M[i] lise la même colonne.
MATRICES = {
    'Y * X * Z':'mul(Z,mul(X,Y))', 'X * R * Y':'mul(Y,mul(R,X))',
    'base * reflect(d, n)':'mul(reflect(d,n),base)',
    'base * normalize(d - u * (2.6 * kn * kn))':'mul(normalize(d-u*(2.6*kn*kn)),base)',
    '(oeil - a.centre) * a.base':'mul(a.base,oeil-a.centre)',
    'dir * a.base':'mul(a.base,dir)', 'a.base * transpose(R)':'mul(transpose(R),a.base)',
    'R * o, w = R * d':'mul(o,R), w = mul(d,R)',
    'B * normalize(reflect(w, ne) + 0.55 * q1)':'mul(normalize(reflect(w,ne)+0.55*q1),B)',
    'B * dd':'mul(dd,B)', 'B * normalize(so + 0.45 * pt + 1e-4)':'mul(normalize(so+0.45*pt+1e-4),B)',
    'float3x3(1.0)':'float3x3(1,0,0,0,1,0,0,0,1)',
    'R*(oo.xy*float2(e,1.f/e))':'mul(oo.xy*float2(e,1.f/e),R)',
    'R*(dd.xy*float2(e,1.f/e))':'mul(dd.xy*float2(e,1.f/e),R)',
    'f.tete * q':'mul(q,f.tete)', 'B * rayon':'mul(rayon,B)',
    'float2x2(1.62f, 1.18f, -1.18f, 1.62f) * p':'mul(p,float2x2(1.62f,1.18f,-1.18f,1.62f))'
}

def syntaxe(s, calcul):
    s = re.sub(r'\(void\)\s*[^;]+;','',s)
    s = re.sub(r'\bm\s*=\s*(\{[^;]*\});',r'{RcMat dx_m=\1; m=dx_m;}',s)
    s = s.replace('int seul = 0)', 'int seul)')
    for avant,apres in MATRICES.items():
        s=s.replace(avant,apres)
    s = re.sub(r'\b(in|out|point|line|linear|sample|matrix|vector|technique|pass|shared|register|sampler|texture|triangle|namespace|precise|centroid|groupshared|unsigned|snorm|unorm|interface|export|uniform|extern|packoffset|row_major|column_major)\b(?!\s*\()',r'dx_\1',s)
    s = re.sub(r'constexpr dx_sampler [^;]*;','',s)
    s = re.sub(r'\b(?:thread const|const thread|constant)\s+(\w+)\s*&',r'const \1 ',s)
    s = re.sub(r'\bthread\s+(\w+)\s*&',r'inout \1 ',s)
    s = re.sub(r'\bconstant float4\s*\*\s*ondes',r'float4 ondes[2]',s)
    s = re.sub(r'\bdevice const float\s*\*\s*dates',r'float dates[8]',s)
    s = re.sub(r'\b(?:static\s+)?(?:constant|constexpr)\b','static const',s)
    s = re.sub(r'\b(\d+)\.h\b',r'\1.f',s)
    s = re.sub(r'\bhalf([234]?)\b',r'float\1',s)
    s = re.sub(r'(?<=\d)h\b','f',s)
    s = re.sub(r'\bushort\s*\(','dx_ushort(',s)
    s = re.sub(r'\bushort([234]?)\b',r'uint\1',s)
    s = re.sub(r'n \*= dx_ushort\((\d+)\);',r'n = (n * \1u) & 65535u;',s)
    s = re.sub(r'\btexture2d<\w+>', 'Texture2D<float4>',s)
    s = re.sub(r'\btexture3d<\w+>', 'Texture3D<float4>',s)
    s = s.replace('depth2d<float>', 'Texture2D<float>')
    s = re.sub(r'\bfract\s*\(', 'frac(', s)
    s = re.sub(r'\bmix\s*\(', 'lerp(', s)
    s = re.sub(r'\bdiscard_fragment\s*\(\)', 'discard',s)
    s = s.replace('as_type<uint>', 'asuint').replace('M_PI_F','3.14159265358979323846f')
    s = re.sub(r'\b(inline|static)\s+(?=\w+\s+\w+\s*\()', '',s)
    s = re.sub(r'\b(\w+)\.get_(width|height|depth)\(\)',r'dx_\2(\1)',s)
    s = appels(s,r'\b(\w+)\.read',lambda m,a: m[1]+'.Load(int3('+a[0]+',0))')
    def ecriture(m,a):
        quoi = a[0]
        if m[1]=='forces':
            quoi+=' .xy'
        if m[1]=='cube':
            quoi+=' .x'
        return m[1]+'['+a[1]+']='+quoi
    s = appels(s,r'\b(\w+)\.write',ecriture)
    def lire(m,a):
        sampler={'equirect':2,'repeatTex':1,'motif':1,'pres':3,'lisse':0,'bord':0,'pc_lin':0,
                 'refletSol':0,'pc_lisse':0,'s':0}[a[0]]
        lod = a[2][6:-1] if len(a)==3 else '0' if calcul else None
        methode = 'SampleLevel' if lod is not None else 'Sample'
        return f'{m[1]}.{methode}(dx_s{sampler},{a[1]}'+(','+lod if lod is not None else '')+')'
    s = appels(s,r'\b(\w+)\.sample',lire)
    # Un seul argument peut être scalaire (répliqué) ou un vecteur de même dimension.
    s = appels(s,r'\b((?:float|int|uint|bool)[234])',lambda m,a:'(('+m[1]+')('+a[0]+'))' if len(a)==1 else m[1]+'('+','.join(a)+')')
    s = re.sub(r'\b(\w+)\s+(\w+)\s*\{\s*\}', r'\1 \2 = (\1)0',s)
    return s

def constantes(d):
    def specialiser(m):
        nom = m[1]
        defaut = '-1' if nom == 'matiereFixe' else '0'
        return f'\n#ifndef TRIP_{nom}\n#define TRIP_{nom} {defaut}\n#define dx_present_{nom} 0\n#else\n#define dx_present_{nom} 1\n#endif\n#define {nom} TRIP_{nom}\n'
    s = '\n'.join(sorties(x) for x in d)
    s = re.sub(r'constant \w+ (\w+)\s*\[\[function_constant\(\d+\)\]\];',specialiser,s)
    return re.sub(r'is_function_constant_defined\((\w+)\)',r'dx_present_\1',s)


ENTETE = """// Trip - construit depuis les fichiers Metal par convertir.py
#define length_squared(x) dot(x,x)
#define copysign(a,b) asfloat((asuint(a) & 0x7fffffffu) | (asuint(b) & 0x80000000u))
#define dfdx ddx
#define dfdy ddy
#define powr pow
#define dx_ushort(x) (uint(x) & 65535u)
#define select(a,b,c) ((c)?(b):(a))
#define max3(a,b,c) max(a,max(b,c))
#define min3(a,b,c) min(a,min(b,c))
SamplerState dx_s0 : register(s0);
SamplerState dx_s1 : register(s1);
SamplerState dx_s2 : register(s2);
SamplerState dx_s3 : register(s3);
"""


def dimensions(s):
    result = []
    for t in sorted(set(re.findall(r'\b(?:RW)?Texture[23]D<\w+>',s))):
        noms=['width','height','depth'][:3 if '3D' in t else 2]
        variables=','.join('xyz'[:len(noms)])
        for k,nom in enumerate(noms):
            if 'dx_'+nom+'(' in s:
                result.append(f'uint dx_{nom}({t} a){{uint {variables}; a.GetDimensions({variables});return {"xyz"[k]};}}')
    return '\n'.join(result)


def entree(nom, definition):
    etape, retour, params, corps = definition
    donnees = {}
    globaux, args, local, finitions = [],[],[],[]
    def lier(typeHLSL, n, reg):
        if reg in donnees:
            raise ValueError(f'{nom} : collision {n} {reg}')
        donnees[reg]=n
        globaux.append(f'{typeHLSL} {n} : register({reg});')
    if nom=='tunnel':
        corps = re.sub(r'constant SommetPorte\* g=.*?const float4 tangente=[^;]*;',
                       'uint debut=n*(porte?3u:2u);float4 point=v[debut],normale=v[debut+1u],tangente=porte?v[debut+2u]:float4(0);',corps,flags=re.S)
    if nom=='ouvertureFige':
        local.append('OvFige g=(OvFige)0;')
        finitions.append('dx_film[0]=g;')
    for m in re.finditer(r'([^\[\]]+?)\s*\[\[(\w+)(?:\((\d+)\))?\]\]',params):
        param = m[1].strip().lstrip(',').strip()
        attribut, indice = m[2],m[3]
        n = re.search(r'(\w+)$',param)[1]
        if attribut=='stage_in':
            args.append(param)
        elif attribut in ('vertex_id','instance_id'):
            args.append(param+' : '+('SV_VertexID' if attribut=='vertex_id' else 'SV_InstanceID'))
        elif attribut=='thread_position_in_grid':
            args.append('uint3 dx_id : SV_DispatchThreadID')
            local.append(f'{param} = dx_id.'+{'uint':'x','uint2':'xy','uint3':'xyz'}[param.split()[0]]+';')
        elif attribut=='threadgroup_position_in_grid':
            args.append('uint3 dx_grp : SV_GroupID')
            local.append(param+'=dx_grp.x;')
        elif attribut=='thread_index_in_threadgroup':
            args.append(param+' : SV_GroupIndex')
        elif attribut=='color':
            lier('Texture2D<float4>','dx_fond','t7')
            local.append('float4 dessous=dx_fond.Load(int3(int2(v.clip.xy),0));')
        elif attribut=='texture':
            ecrit='write' in param
            canal={'forces':'float2','cube':'float'}.get(n,'float4') if ecrit else 'float' if 'depth2d' in param else 'float4'
            typ=('RW' if ecrit else '')+('Texture3D' if '3d' in param else 'Texture2D')+'<'+canal+'>'
            lier(typ,n,('u' if ecrit else 't')+indice)
        elif attribut=='buffer':
            t = re.search(r'(\w+)\s*[*&]',param)[1].replace('atomic_uint','uint')
            if t=='OvFige':
                if nom=='ouvertureFige':
                    lier('RWStructuredBuffer<OvFige>','dx_film','u0')
                else:
                    lier('StructuredBuffer<OvFige>','dx_film','t16')
                    local.append('OvFige '+n+'=dx_film[0];')
            elif '&' in param or n=='ondes':
                tableau='[2]' if n=='ondes' else ''
                donnees['b'+indice]=n
                globaux.append(f'cbuffer dx_b{indice} : register(b{indice}) {{ {t} {n}{tableau}; }};')
            elif 'device' in param:
                ecrit='const' not in param
                reg = ('u1' if n in ('champ','memoireTout') or (nom=='gardeForce' and n=='liste') else 'u0') if ecrit else 't'+str(16+int(indice))
                lier(('RW' if ecrit else '')+f'StructuredBuffer<{t}>',n,reg)
            else:
                lier('StructuredBuffer<'+('float4' if nom=='tunnel' else t)+'>',n,'t'+indice)
        else:
            raise ValueError(param)
    if nom.startswith('garde'):
        ref=re.search(r'device (\w+)& (\w+)=([^;]+);',corps)
        if ref:
            corps=corps.replace(ref[0],ref[0][len('device '):].replace('&',''))
            finitions.append(ref[3]+'='+ref[2]+';')
        corps=corps.replace('atomic_store_explicit(&liste[4],1u,memory_order_relaxed)','{uint avant;InterlockedExchange(liste[4],1u,avant);}')
    if nom in ('eclatSommet','rcPixel'):
        corps=lambdas(corps)
        parts=corps.split('\n',2 if nom=='rcPixel' else 1)
        debut,corps='\n'.join(parts[:-1]),parts[-1]
        globaux.append(debut)
    ann = ''
    cible = ''
    groupe = None
    if etape=='kernel':
        groupe = (8,8,1)
        if nom in ('gardeCompte','gardeTrainee'):
            groupe=(64,1,1)
            local.append('if(c>=g.grille.x*g.grille.y)return;')
        elif nom in ('gardeListe','ouvertureFige'):
            groupe=(1,1,1)
        elif nom.startswith('ouvertureCube'):
            groupe=(4,4,4)
            local.append('if(any(i>=uint3(cube.get_width(),cube.get_height(),cube.get_depth())))return;')
        elif nom.startswith('garde'):
            local.append('if(any(p>=g.grille))return;')
        ann = '[numthreads('+','.join(map(str,groupe))+')]\n'
    elif etape=='fragment' and retour in ('half4','float4'):
        cible=' : SV_Target0'
    corps = ann+retour+' '+nom+'('+','.join(args)+')'+cible+' {\n'+'\n'.join(local)+'\n'+corps+'\n'+'\n'.join(finitions)+'\n}'
    info = {'entree':nom,'profil':{'vertex':'vs_5_0','fragment':'ps_5_0','kernel':'cs_5_0'}[etape],'registres':donnees}
    if groupe:
        info['groupe']=groupe
    return '\n'.join(globaux),corps,info


def film(declarations,nom,ressources):
    # Le pas maximal de StructuredBuffer est de 2 048 octets, plus petit
    # qu'OvFige. Les 169 touffes sont indexées directement, chaque autre
    # champ a sa case de 16 octets, en écriture et en lecture.
    champs = {}
    for d in declarations:
        m = re.fullmatch(r'struct (\w+)\s*\{([^{}]+)\};',d,re.S)
        if m:
            champs[m[1]]=m[2]
    sorties=[]
    avance = 169
    ecrit = nom=='ouvertureFige'
    def parcourir(t,s):
        nonlocal avance
        for ligne in champs[t].split(';'):
            if not ligne.strip():
                continue
            typeChamp,noms=ligne.strip().split(None,1)
            for name in noms.split(','):
                m=re.fullmatch(r'(\w+)(?:\[(\d+)\])?',name.strip())
                var=s+'.'+m[1]
                if var=='g.f.champs':
                    continue
                if typeChamp in champs:
                    parcourir(typeChamp,var)
                    continue
                nb=int(m[2] or 1)
                k={'float':1,'float2':2,'float3':3,'float4':4}[typeChamp]
                prefixe=''
                index=str(avance)
                if m[2]:
                    prefixe=f'[unroll] for(int dx_i=0;dx_i<{nb};++dx_i) '
                    var+='[dx_i]'
                    index+='+dx_i'
                if ecrit:
                    membre=var if k==4 else 'float4('+var+',0'*(4-k)+')'
                    sorties.append(prefixe+'dx_film['+index+']='+membre+';')
                else:
                    sorties.append(prefixe+var+'=dx_film['+index+'].'+'xyzw'[:k]+';')
                avance+=nb
    parcourir('OvFige','g')
    if avance>512:
        raise ValueError('OvFige excède les 8192 octets prévus')
    ressources['tampon_film']=avance*16
    return '\n'.join(sorties)


def corriger_tableaux(nom, source):
    """FXC X3500. Les écritures dans un champ de structure ou un vecteur local exigent des indices constants."""
    if nom in ('gardeCompte', 'gardeForce'):
        # La remise à zéro et les cinq horloges circulaires gardent leurs huit cases.
        source = re.sub(r'for\(int i=0;i<8;\+\+i\)(q\.dates\[i\]=[^;]+;)',
                        lambda m: ''.join(m[1].replace('[i]', f'[{j}]') for j in range(8)), source)

        def horloge(m):
            champ, indice = m.groups()
            return '{' + ''.join(f'if(({indice})=={j}u){champ}[{j}]=g.maintenant;' for j in range(8)) + '}'

        return re.sub(r'(q\.\w+)\[(q\.\w+&7)\]=g\.maintenant;', horloge, source)
    if nom in ('eclatSommet', 'cristalSommet'):
        # Le bloc préserve les conditions et les boucles qui entourent une seule affectation.
        def composante(m):
            vecteur, indice, suite = m.groups()
            return '{' + ''.join(f'if({indice}=={j}){vecteur}.{axe}' +
                                 suite.replace(f'[{indice}]', '.' + axe) for j, axe in enumerate('xyz')) + '}'

        return re.sub(r'\b(centre|e|q|p)\[(axe|l[12]?|j)\]([*\-]?=[^;]+;)', composante, source)
    return source

def corriger_ouverture(nom, source):
    if nom in ('ouvertureImage', 'ouvertureLoin'):
        # Ces fonctions Metal renseignent toutes leurs sorties avant le premier
        # retour. En HLSL, inout forcerait FXC à lire la valeur absente (X4575).
        source = re.sub(r'\bfloat ov_(?:lit|plans|reste|devant)\([^)]*\)',
                        lambda m: m[0].replace('inout ', 'out '), source)
        # Chaque appel à ov_champ développe tout le décor et le personnage.
        # Conserver les quatre évaluations de la normale dans la boucle ov_face.
        normale = 'for (int i = 0; i < 4; ++i) { const float3 u = 0.5773f'
        source = source.replace(normale, '[loop] ' + normale)
    if nom == 'ouvertureImage':
        # Les marches de ov_touche / ov_devant et la composition des deux
        # touches appellent de gros programmes, sans dérivées implicites.
        for boucle in ('for (int i = 0; i < 9 && t < fin; ++i) { const float3 h = ov_champ(',
                       'for (int i = 0; i < 12 && t < fin; ++i) { const float3 h = ov_champ(',
                       'for (int j = 0; j < 2; ++j) if (part[j] > 0.03f)'):
            source = source.replace(boucle, '[loop] ' + boucle)
        # FXC peut charger h[j] avant de vérifier part[j]. Le second contact
        # est absent au milieu des surfaces, il doit quand même être défini.
        source = source.replace('OvTouche h[2];',
                                'OvTouche h[2] = {(OvTouche)0, (OvTouche)0};')
        source = source.replace('int ms[4];', 'int ms[4] = {0, 0, 0, 0};')
        # FXC évalue les deux côtés de || même au premier tour où a2 vaut -1.
        source = source.replace('a2 < 0 || ds[i] < ds[a2]', 'a2 < 0 || ds[i] < ds[max(a2, 0)]')
        # Écrire les quatre composantes par indices littéraux, y compris les paramètres de sortie.
        source = re.sub(r'for \(int i = 0; i < 4; \+\+i\) (ds\[i\] = ov_lit\([^;]+;)',
                        lambda m: ''.join(re.sub(r'\bi\b', str(i), m[1]) for i in range(4)), source)
        # FXC refuse le ternaire de structures. Seul ov_matLui modifie peau.
        source = re.sub(
            r'\bconst OvMat s = lui \? (ov_matLui\([^;]+?\)) : (ov_matiere\([^;]+?\));',
            r'OvMat s; if (lui) { s = \1; } else { s = \2; }', source)
    elif nom == 'ouvertureLoin':
        # Une écriture dans om[j] pousse FXC à dérouler les boucles de lumière et d’ombre.
        source = source.replace('om[j] = a * a * (3.f - 2.f * a);',
            'float valeur = a * a * (3.f - 2.f * a); if (j == 0) om.x = valeur; else if (j == 1) om.y = valeur; else om.z = valeur;')
        source = source.replace('for (int j = 0; j < 3; ++j) {\n        const float3 q = l.p[j]',
                                '[loop] for (int j = 0; j < 3; ++j) {\n        const float3 q = l.p[j]')
        # Les deux volumes ont un seul mip. Les gradients implicites de
        # Sample forceraient FXC à dérouler les marches des rayons et ombres.
        source = re.sub(r'\b(lieu|lui)\.Sample\((dx_s0,[^;]+?)\)\.r\b',
                        r'\1.SampleLevel(\2,0.f).r', source)
        source = re.sub(r'(?<!\[loop\] )for (?=\(int i = 0; i < (?:64 && e < loin|\(ovScene == 4 \? 44 : 14\) && y < fin);)',
                        r'[loop] for ', source)
    return source

def regrouper_envol(source):
    # FXC développe le décor entier à chaque appel de lieuEnvol. Garder un
    # seul site d'appel pour les parois, le fond et les obstacles. Si les
    # trois appels Metal changent, conserver alors le code d'origine.
    a = source.index('{', source.index('float3 tripAilleurs('))
    b = fin(source, a)
    original = re.sub(r'\s+', '', source[a+1:b])
    motif = (
        r'constintgenre=tripGenre\(t\),varie=tripVariante\(t\);'
        r'if\(t\.confort<\.5f\)returnlieuEnvol\(genre,varie,regard,t\.envol,t\.retour,t\.temps,t\.battement,t\.mesure,t\.reglages\.y\);'
        r'constfloatvol=([^;]+);float3c=\(\(float3\)\(0\.f\)\);'
        r'if\(vol<1\.f\)c=lieuEnvol\(genre,varie,regard,0\.f,0\.f,0\.f,0\.f,0\.f,t\.reglages\.y\);'
        r'if\(vol>0\.f\)c=lerp\(c,lieuEnvol\(genre,varie,regard,\.5f,0\.f,0\.f,0\.f,0\.f,t\.reglages\.y\),vol\);returnc;')
    vol = re.fullmatch(motif, original)
    if not vol:
        return source
    # En Confort, vol == 1 saute la première vue mais conserve le lerp
    # depuis le noir. À vol == 0 seule la première vue est calculée.
    boucle = f"""
    const int genre=tripGenre(t),varie=tripVariante(t);
    const bool direct=t.confort<.5f;
    float vol=0.f;
    if(!direct)vol={vol[1]};
    float3 c=((float3)(0.f));
    const int debut=vol<1.f?0:1, fin=vol>0.f?2:1;
    [loop] for(int i=debut;i<fin;++i){{
        const float3 vue=lieuEnvol(genre,varie,regard,
            direct?t.envol:(i==0?0.f:.5f),direct?t.retour:0.f,direct?t.temps:0.f,
            direct?t.battement:0.f,direct?t.mesure:0.f,t.reglages.y);
        if(i==0)c=vue;
        else c=lerp(c,vue,vol);
    }}
    return c;
"""
    return source[:a+1] + boucle + source[b:]


def specialiser_dx(nom, source):
    # Écarter les appels hors variante avant l'expansion des fonctions par FXC.
    # Les macros TRIP_k* ont les mêmes valeurs que les constantes Metal.
    if nom == 'voilePresences':
        for fonction, masque in [('Couloir','Chair'),('Vol','Gouffre')]:
            debut=source.index('float4 enfer'+fonction+'De(')
            a=source.index('{',debut)
            b=fin(source,a)
            corps=source[a+1:b]
            # Le test de présence dans enferPresence garantit que le résultat
            # ne sert que si la passe correspondante est active.
            arguments='v,t,pente' if fonction=='Couloir' else 'v,t'
            choix=f"""
#if TRIP_kSans{masque}
    return float4(0.f,0.f,0.f,0.f);
#elif !dx_present_kEnferVariante
{corps}
#elif TRIP_kEnferVariante == 1
    return enfer1{fonction}({arguments});
#elif TRIP_kEnferVariante == 2
    return enfer2{fonction}({arguments});
#else
    return enfer{fonction}({arguments});
#endif
"""
            source=source[:a+1]+choix+source[b:]
        source=re.sub(r'^ +if\(avecAstral&&tripAstral\(t\)\).+$',
                      r'#if !TRIP_kSansAstral\n\g<0>\n#endif',source,flags=re.M)
        source=re.sub(r'^ +if\(\(avecChair\|\|avecGouffre\).+$',
                      r'#if !TRIP_kSansChair || !TRIP_kSansGouffre\n\g<0>\n#endif',source,flags=re.M)
    if nom == 'surface':
        source=regrouper_envol(source)
        debut=source.index('float4 surface(')
        a=source.index('if(lieuQuitte){',debut)
        b=fin(source,source.index('{',a))
        c=fin(source,source.index('{',debut))
        source=(source[:a]+'\n#if TRIP_kLieuQuitte\n'+source[source.index('{',a):b+1]
                +'\n#else\n'+source[b+1:c]+'\n#endif\n'+source[c:])
    if nom.startswith('ouverture') and 'float ov_lieu(' in source:
        a=source.index('{',source.index('float ov_lieu('))
        b=fin(source,a)
        corps=source[a+1:b]
        # Reprendre jusqu'aux arguments des cinq appels Metal, sans réécrire
        # les décalages de chambre et de bougies. Si le sélecteur change de
        # forme, conserver son corps original au lieu de choisir un mauvais lieu.
        modeles=[]
        for i,lieu in enumerate(('chambre','foret','plage','bougies','bain')):
            condition=rf'if \(ovScene == {i}\) ' if i<4 else ''
            modeles.append(condition+rf'(return ov_{lieu}\([^;]+;)')
        selection=re.fullmatch(r'\s*'+r'\s+'.join(modeles)+r'\s*',corps)
        if not selection:
            return source
        retours=selection.groups()
        choix=[]
        for i,retour in enumerate(retours):
            choix.append(('#if' if i==0 else '#elif')+f' dx_present_kScene && TRIP_kScene == {i}')
            choix.append(retour)
        choix.extend(['#else',corps,'#endif'])
        source=source[:a+1]+'\n'+'\n'.join(choix)+'\n'+source[b:]
    return source


def adapter_fxc(nom, source):
    source = corriger_tableaux(nom, source)
    source = corriger_ouverture(nom, source)
    if nom == 'objetPixel':
        # La profondeur écrite est identique. Le test conservatif Metal
        # impose une interpolation interdite à cette entrée en D3D11.
        source = source.replace('SV_DepthGreaterEqual', 'SV_Depth')
    if nom == 'rcPixel':
        # FXC étend la portée de l'indice de boucle au bloc entier.
        source = re.sub(r'float3 k = p - float3\(0,-25,6\);[^\n]+',
                        lambda m: re.sub(r'\bk\b', 'dx_pince', m[0]), source)
    if nom == 'voilePresences':
        # La pose des deux côtés écrit dans les tableaux de ChoseEnveloppe.
        debut = source.index('ChoseEnveloppe chose_enveloppe(')
        boucle = source.index('for (int i = 0; i < 2; i++) {', debut)
        ouverture = source.index('{', boucle)
        fin_bloc = fin(source, ouverture)
        corps = source[ouverture:fin_bloc+1]
        source = source[:boucle] + ''.join(re.sub(r'\bi\b', str(i), corps) for i in range(2)) + source[fin_bloc+1:]
    if nom == 'surface':
        # Le lot Direct3D regroupe les matériaux. La variable mat vaut
        # matiereFixe si elle est définie, sinon elle vient de la pose.
        source = source.replace('if(matiereFixe==3&&trip.reglages.z>.5f)',
                                'if(mat==3&&trip.reglages.z>.5f)')
        # Les marches imbriquées du Récif sont reprises dans le fond, les
        # parois et les obstacles. Empêcher FXC de dupliquer chaque pas.
        # Ces fonctions procédurales n'emploient pas de dérivées implicites.
        for signature in ('float3 re_paysage(', 'float re_corail(', 'float3 re_essaim(',
                          'float3 re_meduse(', 'float3 re_abysse('):
            debut = source.find(signature)
            if debut < 0:
                continue
            a = source.index('{', debut)
            b = fin(source, a)
            corps = re.sub(r'\bfor(?=\s*\()', '[loop] for', source[a:b])
            source = source[:a] + corps + source[b:]
        # Les sorties coeur et plein sont renseignées avant tout retour,
        # y compris quand une itération saute le banc de poissons (X4575).
        source = re.sub(r'\bfloat3? re_(?:polype|banc)\([^)]*\)',
                        lambda m: m[0].replace('inout ', 'out '), source)
        # Sélectionner la fonction avant le développement des appels par FXC.
        # Les textures, le relief et le ciel proviennent du même décor.
        for fonction, args in [('Envol','regard,envol,retour,temps,bat,mes,pixel'),
                               ('Couleur','p,jeu'), ('Matiere','p,couleur,hdr'), ('Lieu','p,k')]:
            type_retour = 'TripLieu' if fonction == 'Lieu' else 'float3'
            debut = source.index(type_retour+' lieu'+fonction+'(')
            ouverture = source.index('{',debut)
            fin_bloc = fin(source, ouverture)
            choix = ['\n#if dx_present_kLieuGenre']
            for g,variantes in [(1,['prisme','prisme1','prisme2','prisme3']),
                                 (2,['dub0','dub1','dub2','dub']), (3,['enfer'])]:
                for v, prefixe in enumerate(variantes):
                    condition = 'if' if len(choix)==1 else 'elif'
                    choix.append(f'#{condition} TRIP_kLieuGenre == {g} && TRIP_kLieuVariante == {v}')
                    choix.append(f'return {prefixe}{fonction}({args});')
            neutre = 'tripLieuFerme()' if fonction == 'Lieu' else 'float3(0,0,0)'
            choix += ['#else',f'return {neutre};','#endif','#else',
                      source[ouverture+1:fin_bloc],'#endif\n']
            source = source[:ouverture+1] + '\n'.join(choix) + source[fin_bloc:]
    return specialiser_dx(nom, source)


def hlsl(d,f,nom,e):
    globaux,corps,info=entree(nom,e)
    libs=utiles(f,corps)
    precedent=[]
    for bloc in [libs,globaux,corps]:
        bloc = re.sub(r'return\s+(\{[^;]*\});',lambda m:'{ '+('Facette' if bloc==libs else e[1])+' dx_ret='+m[1]+'; return dx_ret; }',bloc)
        precedent.append(bloc)
    if nom.startswith('ouverture'):
        globalFilm=next(l for l in precedent[1].splitlines() if 'StructuredBuffer<OvFige>' in l)
        precedent[1]=precedent[1].replace(globalFilm,'')
        precedent.insert(0,globalFilm.replace('StructuredBuffer<OvFige>','StructuredBuffer<float4>'))
        transfert=film(d,nom,info)
        if nom=='ouvertureFige':
            precedent[-1]=precedent[-1].replace('dx_film[0]=g;',transfert)
        else:
            precedent[-1]=re.sub(r'OvFige (g|fige)=dx_film\[0\];',lambda m:'OvFige '+m[1]+';\n'+re.sub(r'\bg\.',m[1]+'.',transfert),precedent[-1])
    source='\n'.join([constantes(d)]+precedent)
    source=source.replace('float4 champs[169];','').replace('f.champs[','dx_film[')
    source=source.replace('bool reflet = false','bool reflet').replace('ov_cielPlage(d, T)','ov_cielPlage(d, T, false)')
    source=adapter_fxc(nom,syntaxe(source,e[0]=='kernel'))
    return ENTETE+dimensions(source)+'\n'+source+'\n',info


def generer(rep,filtre=None):
    manifeste={}
    for dossier,s in sources():
        if filtre and dossier and not re.search(filtre,dossier+'rcPixel') and not re.search(filtre,dossier+'rcSommet'):
            continue
        s=pretraiter(s).replace('__attribute__((noinline))','').replace('static inline ','static ').replace('dp_aperçuMer','dp_apercuMer')
        d,f,entrees=extraire(s)
        if 'pp_proche' in f:
            orig=f['pp_proche'][0]
            f['pp_proche']=[orig.replace('thread const float3* pal','float3 pal[16]')]
            f['decor']=[bloc.replace('pp_proche(pow(', 'pp_proche4(pow(') for bloc in f['decor']]
            f['pp_proche4']=[orig.replace('thread const float3* pal','float3 pal[4]').replace('pp_proche(','pp_proche4(')]
        for cle,blocs in f.items():
            f[cle]=[lambdas(bloc) for bloc in blocs]
        for nom,e in entrees.items():
            if filtre and not re.search(filtre,dossier+nom):
                continue
            chemin=dossier+nom+'.hlsl'
            source,info=hlsl(d,f,nom,e)
            (rep/dossier).mkdir(parents=True,exist_ok=True)
            (rep/chemin).write_text(source,encoding='utf-8')
            manifeste[chemin]=info
    # Direct3D ne résout pas la profondeur via ResolveSubresource.
    if not filtre or re.search(filtre,'profondeurMS'):
        rep.mkdir(parents=True,exist_ok=True)
        (rep/'profondeurMS.hlsl').write_text("""Texture2DMS<float,4> sceneZ : register(t0);
float profondeurMS(float4 p : SV_Position) : SV_Target0 {
    return sceneZ.Load(int2(p.xy),0);
}
""",encoding='utf-8')
        manifeste['profondeurMS.hlsl']={'entree':'profondeurMS','profil':'ps_5_0','registres':{'t0':'sceneZ'}}
    (rep/'programmes.json').write_text(json.dumps(manifeste,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    return manifeste


def variantes_dx(nom):
    # Le test sans macros vérifie le chemin de repli des programmes.
    yield {}
    if nom.startswith('ouverture'):
        for scene in range(5):
            for matin in (0,1):
                yield dict(kScene=scene,kMatin=matin)
    if nom == 'surface':
        for genre,nombre in enumerate((1,4,4,1)):
            for variante in range(nombre):
                for quitte in (0,1):
                    yield dict(kLieuGenre=genre,kLieuVariante=variante,kLieuQuitte=quitte,matiereFixe=-1)
    if nom == 'voilePresences':
        for masque in ('011','001','101','100','010','000'):
            for variante in range(1 if masque=='011' else 3):
                yield dict(kSansAstral=masque[0],kSansChair=masque[1],kSansGouffre=masque[2],kEnferVariante=variante)
        # Mélange dynamique des variantes si l'hôte ne fige que les passes.
        yield dict(kSansAstral=1,kSansChair=0,kSansGouffre=0)


def verifier(rep,programmes,outillage):
    with tempfile.TemporaryDirectory() as d:
        erreurs=total=0
        for chemin,info in programmes.items():
            stage={'vs':'vert','ps':'frag','cs':'comp'}[info['profil'][:2]]
            for macros in variantes_dx(info['entree']):
                total+=1
                defs=[f'-DTRIP_{k}={v}' for k,v in macros.items()]
                cmd=[outillage,'-D','-V','-Od','-S',stage,'-e',info['entree'],*defs,str(rep/chemin),'-o',str(Path(d)/'temoin.spv')]
                r=subprocess.run(cmd,capture_output=True,text=True)
                if r.returncode or 'Entry point not found' in r.stdout:
                    erreurs+=1
                    print(chemin, macros, r.returncode, r.stdout+r.stderr,flush=True)
        print(f'{total-erreurs}/{total} entrées et variantes compilées.')
        if erreurs:
            raise SystemExit(1)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('dossier',type=Path)
    p.add_argument('--verifier',metavar='GLSLANGVALIDATOR')
    p.add_argument('--seulement',metavar='REGEX')
    a=p.parse_args()
    programmes=generer(a.dossier,a.seulement)
    print(f'{len(programmes)} entrées générées.',flush=True)
    if a.verifier:
        verifier(a.dossier,programmes,a.verifier)
