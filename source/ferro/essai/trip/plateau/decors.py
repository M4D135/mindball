"""Les quatre autres lieux du film. Modèles et matières originaux, CC0 1.0.

Tous les points sont en mètres. Le centre du jean est à l'origine ; les
talons sont à y=-.72. Les deux moteurs dessinent les deux côtés des étoffes.
"""
from math import pi, tau, sin, cos, sqrt
from random import Random
from mathutils import Vector as V, Euler
from atelier import mat, objet, boite, ovale, tube, trait, tours, source
import bougies
import salle_eau

cercle = bougies.cercle
bains = salle_eau.bains

class _Lot:
    def __init__(self, m):
        self.m = m
        self.p = []
        self.f = []
    def _add(self, pts, faces):
        if not pts:
            return
        b = len(self.p)
        self.p.extend(pts)
        sh = [tuple(i + b for i in fc) for fc in faces]
        self.f.extend(sh)
    def tri(self, a, b, c):
        self._add([a, b, c], [(0, 1, 2)])
    def quad(self, a, b, c, d):
        self._add([a, b, c, d], [(0, 1, 2, 3)])
    def box(self, c, s):
        dx, dy, dz = s[0] * .5, s[1] * .5, s[2] * .5
        v = [(c[0]-dx, c[1]-dy, c[2]-dz), (c[0]+dx, c[1]-dy, c[2]-dz), (c[0]+dx, c[1]+dy, c[2]-dz), (c[0]-dx, c[1]+dy, c[2]-dz), (c[0]-dx, c[1]-dy, c[2]+dz), (c[0]+dx, c[1]-dy, c[2]+dz), (c[0]+dx, c[1]+dy, c[2]+dz), (c[0]-dx, c[1]+dy, c[2]+dz)]
        self._add(v, [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)])
    def build(self, nom, doux=False):
        if self.p:
            return objet(nom, self.p, self.f, self.m, doux)

def _T(pts, p, rot):
    m = Euler(rot).to_matrix()
    return [tuple(V(p) + m @ V(q)) for q in pts]


def _planche(corail, jaune, bleu, creme):
    """Planche bombée. Les bandes suivent les rails, sur les deux faces."""
    centre, rot = (-2.61, 1.14, .741), (-.19, -.13, .58)
    def point(a, u):
        f = sqrt(max(0., 1.-u*u))
        return (.231*f*(1.+.09*u)*cos(a), .043*f*sin(a)-.061*u**4, .813*u)
    limites = [-1.,-.94,-.85,-.78,-.56,-.49,-.4,-.29,-.21,-.17,-.13,.01,.2,.37,.43,.46,.55,.59,.66,.7,.77,.85,.9,.94,.98,1.]
    couleurs = {3:bleu, 5:jaune, 6:creme, 8:creme, 13:creme, 14:jaune, 15:bleu,
                16:creme, 17:jaune, 18:creme, 20:bleu}
    for j, (bas, haut) in enumerate(zip(limites, limites[1:])):
        n = 28
        pts = [point(i*tau/n,u) for u in (bas,haut) for i in range(n)]
        faces = []
        for i in range(n):
            k = (i+1)%n
            if bas == -1.:
                faces.append((0, n+k, n+i))
            elif haut == 1.:
                faces.append((i,k,n))
            else:
                faces.append((i,k,n+k,n+i))
        objet("Surf", _T(pts,centre,rot), faces, couleurs.get(j,corail),True)
    trait("Latte de bois", _T([(0.,point(-pi/2,u)[1]-.001, .813*u) for u in limites],centre,rot), .005,creme)
    p = _T([(0.,-.059,-.648)],centre,rot)[0]
    trait("Cordon du surf", [p, (-2.36,.914,.041), (-2.28,.86,.023), (-2.35,.817,.016)], .007, bleu)


def _palmier(x, y, hauteur, rayon, pente, bois, anneau, feuille, rng, loin=False):
    """Les anneaux et les palmes sont placés sur la courbe du tronc."""
    def pied(t):
        return (x+pente*t*t, y+.21*t, -.21+hauteur*t)
    n = 8 if loin else 23
    for i in range(n):
        a,b = i/n, (i+1)/n
        r = rayon*(1.-.45*a)
        tube("Écorce", pied(a),pied(b),r,bois,fin=rayon*(1.-.45*b),n=10)
        if not loin:
            tube("Cicatrice", pied(b-.011),pied(b), r*1.018, anneau, fin=r*1.08, n=12)
    c = V(pied(1.))
    lot = _Lot(feuille)
    for k in range(12):
        a = k*2.39996
        d = V((cos(a),sin(a),0.))
        normal = V((-sin(a),cos(a),0.))
        longueur = (.86 if loin else 1.62)*rng.uniform(.75,1.18)
        def tige(t):
            return c+d*longueur*t+V((0.,0.,longueur*t*(.62+.28*sin(k*1.7)-1.03*t)))
        trait("Nervure", [tige(i/12.) for i in range(13)], .012 if loin else .018, feuille, n=5)
        nfol = 10 if loin else 26
        for j in range(nfol):
            t = (j+.4)/nfol
            for sens in (-1,1):
                u = longueur*(.085+.205*sin(pi*t))
                bord = tige(t)+u*(.62*d+.92*sens*normal+V((0,0,-.7-.22*sin(j*1.26))))
                a0, a1 = tige(t-.45/nfol), tige(t+.45/nfol)
                pli = (bord+tige(t))*.5+V((0,0,.047))
                lot.quad(a0, a1, pli+.021*d, pli-.021*d)
                lot.tri(pli-.021*d,pli+.021*d,bord)
    lot.build("Palmes")
    if not loin:
        for i in range(7):
            ovale("Noix", c+V((.114*sin(i*2.4),.114*cos(i*2.4),-.105-.055*cos(i))),
                  (.09,.08,.102),anneau,rot=(.19,.25,i),n=12,h=6)


def _sable(x, y):
    r = sqrt(x*x + max(0., abs(y+.4)-.48)**2)
    haut = min(1.,max(0.,r-.45)*2.) * (.03+.021*sin(x*2.1)*cos(y*2.8))
    pente = max(0., y-.8)
    return max(-.29, haut-.16*pente) + .029*sin(x*1.9+y*2.3)*min(1.,pente)


def _flamme(p, rayon, h, m, phase):
    """Une flamme effilée dont le pied rejoint la mèche ou les braises."""
    pts, faces = [p], []
    for j in range(1, 9):
        t = j/9.
        r = rayon*sqrt(t)*(1-t)*2.5
        for i in range(12):
            a = tau*i/12
            pts.append((p[0]+r*cos(a)+t*t*rayon*sin(phase+t*6.),
                        p[1]+r*sin(a)+t*t*rayon*.4*cos(phase+t*6.), p[2]+h*t))
        for i in range(12):
            u = 1+12*(j-1)+i
            v = 1+12*(j-1)+(i+1)%12
            faces.append((0,v,u) if j==1 else (u-12,v-12,v,u))
    pts.append((p[0]+rayon*sin(phase+6.),p[1]+rayon*.4*cos(phase+6.),p[2]+h))
    faces.extend((85+i,85+(i+1)%12,97) for i in range(12))
    objet("Flamme",pts,faces,m,True)

def _lame(lot, base, dx, dy, h, lean, w):
    px, py = -dy, dx
    prev = None
    for i in range(4):
        t = i / 3.0
        cx = base[0] + dx * lean * h * t * t
        cy = base[1] + dy * lean * h * t * t
        cz = base[2] + h * t * (1 - 0.18 * t)
        hw = w * (1 - 0.75 * t)
        left = (cx + px * hw, cy + py * hw, cz)
        right = (cx - px * hw, cy - py * hw, cz)
        if prev is not None:
            lot.quad(prev[0], prev[1], right, left)
        prev = (left, right)

def _fronde(lot, base, ang, length, height, width):
    dx, dy = cos(ang), sin(ang)
    px, py = -dy, dx
    prev = None
    for i in range(7):
        t = i / 6.0
        cx = base[0] + dx * length * t
        cy = base[1] + dy * length * t
        cz = base[2] + height * t * (1 - 0.45 * t)
        hw = width * (1 - 0.8 * t) * (0.7 + 0.3 * sin(t * 3.14))
        left = (cx + px * hw, cy + py * hw, cz)
        right = (cx - px * hw, cy - py * hw, cz)
        if prev is not None:
            lot.quad(prev[0], prev[1], right, left)
        if 1 <= i <= 5:
            pl = width * 3.0 * sin(pi * t) + width * 0.8
            lot.tri(prev[0], (cx + px * pl * .55, cy + py * pl * .55, cz + .035), (cx + px * pl, cy + py * pl, cz + .04))
            lot.tri(prev[1], (cx - px * pl, cy - py * pl, cz + .04), (cx - px * pl * .55, cy - py * pl * .55, cz + .035))
        prev = (left, right)

def _fougere(lot, x, y, s, rng):
    for k in range(6):
        ang = k * tau / 6 + rng.uniform(-0.25, 0.25)
        _fronde(lot, (x, y, -.035), ang, s * rng.uniform(0.55, 0.95), s * rng.uniform(0.28, 0.45), 0.055 * s)

def _arbre(x, y, s, rng, m_tr, m_fe, loin=False):
    tours("tronc", (x, y, 0.0), [(0.0, 0.0), (0.30 * s, 0.02), (0.34 * s, 0.45), (0.25 * s, 1.1), (0.30 * s, 1.7), (0.20 * s, 2.6), (0.13 * s, 3.4), (0.06 * s, 4.1), (0.0, 4.4)], m_tr, n=8 if loin else 10, rot=(rng.uniform(-0.06, 0.06), rng.uniform(-0.06, 0.06), rng.uniform(0.0, 3.14)))
    for k in range(4):
        a = k * tau / 4 + rng.uniform(-0.3, 0.3)
        tube("racine", (x + cos(a) * 0.18, y + sin(a) * 0.18, 0.14), (x + cos(a) * 0.68 * s, y + sin(a) * 0.68 * s, 0.02), 0.09 * s, m_tr, fin=0.04 * s, n=7)
    if loin:
        ovale("cime_loin", (x, y, 4.6 * s), (1.0 * s, 1.0 * s, 0.55 * s), m_fe, n=10, h=5)
        return
    for k in range(3):
        a = rng.uniform(0.0, tau)
        tube("branche", (x, y, 2.4 * s), (x + cos(a) * 1.15 * s, y + sin(a) * 1.15 * s, 3.5 * s), 0.07 * s, m_tr, fin=0.03 * s, n=7)
    for k in range(3):
        a = k * tau / 3 + rng.uniform(-0.4, 0.4)
        ovale("cime", (x + cos(a) * 0.65 * s, y + sin(a) * 0.65 * s, 4.2 * s + rng.uniform(-0.2, 0.3) * s), (0.85 * s, 0.85 * s, 0.5 * s), m_fe, n=10, h=5)

def _tente(toile, lisiere, duvet, metal):
    """Coutures dans le prolongement de la toile, avec une ouverture en ogive."""
    plancher = mat("F_tapis", "423041", rug=.8, bruit=21)
    porte = mat("F_porte", "ffc477", bruit=15, grain=.0012, lueur=.38, jour=.035)
    filet = mat("F_ourlet", "ffd885", bruit=30, lueur=.18, jour=.02)
    centre = (.91, 1.83, .022)
    def dome(a, t, r=1.):
        # Bas tendu entre les piquets ; la silhouette se referme au sommet.
        pli = .018*sin(6.*pi*t+2.*sin(a*5.)) + .009*sin(25.*a-9.*t)
        f = cos(t*pi*.5)*r*(1.-(.037+pli)*sin(4.*a)**2*sin(pi*t))
        return (centre[0]+.97*f*sin(a), centre[1]-.9*f*cos(a), .022+1.08*sin(t*pi*.5))
    def angle_porte(t):
        return .49*sqrt(max(0., 1.-(t/.6)**2))
    for k in range(-4, 4):
        points, faces = [], []
        for j in range(15):
            for i in range(9):
                a = (k+i/8.)*pi/4
                if k in (-1, 0) and j<9:
                    bord = angle_porte(j/15.)
                    a = bord+(pi/4-bord)*i/8. if k==0 else -pi/4+(pi/4-bord)*i/8.
                points.append(dome(a, j/15.))
                if j and i:
                    b = len(points)-1
                    faces.append((b-10,b-9,b,b-1))
        points.append(dome(0., 1.))
        for i in range(8):
            faces.append((126+i,127+i,135))
        objet("Panneau de toile", points, faces, toile if k in (-1,0,2,-3) else porte, True)
        if k:
            a = k*pi/4.
            trait("Arceau", [dome(a,j/20.,1.012) for j in range(21)], .012, lisiere, n=7)
            trait("Surpiqûre", [dome(a+.025,j/20.,1.012) for j in range(21)], .003, filet, n=5)
    entree = [dome(-angle_porte(j/15.), j/15., 1.014) for j in range(10)]
    entree += [dome(angle_porte(j/15.), j/15., 1.014) for j in reversed(range(9))]
    trait("Fermeture", entree, .019, lisiere)
    trait("Cordon", [(x,y-.014,z) for x,y,z in entree], .007, filet)
    trait("Ourlet", [dome(i*tau/64, .015, 1.01) for i in range(64)], .035, lisiere, ferme=True)
    ovale("Tapis de sol", centre, (.965,.885,.035), plancher, n=40, h=6)
    # Les plis et leur passepoil partagent le même profil de duvet écrasé.
    def couchage(a, d, r=1.):
        bord = sqrt(max(0.,1.-d*d))
        b = .095 + .005*cos(8*pi*d) - .007*cos(a*3+d)*sin(4.*d)
        return (.92+.353*r*cos(a)*bord, 1.24+.464*d, .107+b*r*sin(a)*bord)
    points = [couchage(tau*i/32, (j-20)/21.) for j in range(41) for i in range(32)]
    faces = [(32*j+i,32*(j+1)+i,32*(j+1)+(i+1)%32,32*j+(i+1)%32)
             for j in range(40) for i in range(32)]
    points += [couchage(0.,-1.),couchage(0.,1.)]
    for i in range(32):
        faces += [(1312, i,(i+1)%32),(1313,1280+(i+1)%32,1280+i)]
    objet("Duvet", points, faces, duvet, True)
    for i in range(8):
        trait("Bourrelet", [couchage(a*pi/24,(i-3.5)/4.,1.01) for a in range(25)], .004, lisiere, n=5)
    ovale("Oreiller rayé", (.93,1.72,.175), (.324,.20,.133), filet, rot=(.3,0.,-.07), n=26, h=10)
    for a in (-2.11, -.79, .79, 2.11):
        p = dome(a, .42, 1.01)
        q = dome(a, .01, 1.29)
        trait("Hauban", [p, q], .003, filet, n=5)
        tube("Piquet", (q[0],q[1],-.05), (q[0]+.02,q[1],.06), .008, metal)


def _amanites(rng, pied, chapeau, lamelle, tache):
    """Les verrues suivent la courbure du chapeau."""
    for cx, cy, echelle in [(-.88,.65,.92), (-2.09,1.45,1.17), (.71,-.23,.76),
                            (-.68,-.74,.54), (-2.38,2.73,.81), (1.51,.42,.8)]:
        for k, (dx, dy, s) in enumerate([(0.,0.,1.), (.235,-.03,.59), (-.18,-.105,.48),
                                         (.124,-.175,.38), (-.106,.21,.71)]):
            x, y = cx+dx*echelle, cy+dy*echelle
            s *= echelle*rng.uniform(.92,1.08)
            h, r = s*.285, s*.141
            tours("Volva", (x,y,-.045),
                  [(0.,0.),(.047*s,.03),(.052*s,.075),(.026*s,h*.72+.045),(.022*s,h+.043),(0.,h+.047)],
                  pied, n=14)
            tours("Collerette", (x,y,h*.71), [(.024*s,.024*s),(.049*s,0.),(.045*s,.014*s),(.021*s,.027*s)],
                  lamelle, n=14)
            for j in range(18):
                a = j*tau/18
                tube("Lamelle", (x+.024*s*cos(a),y+.024*s*sin(a),h-.015*s),
                     (x+r*.95*cos(a),y+r*.95*sin(a),h-.009*s), .0032*s, lamelle, n=4)
            ovale("Hyménium", (x,y,h-.003*s), (r*.99,r*.99,.018*s), lamelle, n=24, h=5)
            profil = [(0.,.0),(r,.0)]
            profil.extend((r*cos(a*pi/18),.104*s*sin(a*pi/18)) for a in range(1,10))
            tours("Chapeau", (x,y,h), profil, chapeau, n=24)
            for j in range(18 if k == 0 else 9):
                a = j*2.39996 + .05*rng.random()
                u = sqrt((j+.6)/(18 if k == 0 else 9))*.95
                z = sqrt(1.-u*u)
                p = x+cos(a)*r*u, y+sin(a)*r*u, h+.104*s*z
                rayon = rng.uniform(.006,.017)*s
                ovale("Moucheture", p, (rayon,rayon*.84,.005*s),
                      tache, rot=(0.,.92*u,a),n=6,h=3)


def foret():
    rng = Random(2718)
    m_sol = mat("F_sol", "63713d", rug=.95, bruit=21, autre="271e14", grain=.012)
    m_herbe = mat("F_herbe", "75a649", rug=1., bruit=12, autre="385626", classe=62)
    m_foug = mat("F_fougere", "3f7038", rug=1., bruit=10, autre="274a20", classe=62)
    m_mousse = mat("F_mousse", "2f5a33", rug=1., bruit=22, grain=.008, autre="1d3a20")
    m_tronc = mat("F_tronc", "925e30", rug=.95, bruit=11, grain=.021, autre="281e15")
    m_loin = mat("F_loin", "3a4a5e", rug=1., bruit=5, autre="223040")
    m_feuille = mat("F_feuille", "2f5d33", rug=1., bruit=8, autre="1d4023", classe=62)
    m_feuille2 = mat("F_feuille2", "3e7040", rug=1., bruit=8, autre="234a26", classe=62)
    m_tente = mat("F_tente", "de6922", rug=.7, bruit=5, grain=.0016, autre="a34413", lueur=.27, jour=.02)
    m_tente_f = mat("F_tente_fonce", "8f3f14", rug=.85, bruit=4)
    m_verre = mat("F_verre", "ffb84d", rug=.3, lueur=2.2, jour=.15)
    m_metal = mat("F_metal", "3a3a3a", rug=.45, metal=.7)
    m_pierre = mat("F_pierre", "6b6f6a", rug=.95, bruit=8, grain=.01, autre="4a4e4a")
    m_pierre2 = mat("F_pierre2", "8a8d84", rug=.95, bruit=8, autre="666a62")
    m_chapeau = mat("F_chapeau", "c43a2a", rug=.55, bruit=6, autre="96281c", classe=64)
    m_pied = mat("F_pied", "e8dcc0", rug=.85, bruit=3, classe=69)
    m_lamelle = mat("F_lamelle", "f2e8d0", rug=.95)
    m_tache = mat("F_tache", "f5eede", rug=.6)
    m_vers = mat("F_vers", "b8f2b0", rug=.5, lueur=3., jour=0., classe=63)
    m_duvet = mat("F_duvet", "528b9c", rug=.88, bruit=66, grain=.0015, autre="2f535b", lueur=.12, jour=0.)
    m_fleur = mat("F_fleur", "e8c84a", rug=.7, lueur=.2, jour=.4)
    m_feuille_sol = mat("F_feuille_sol", "8a5a26", rug=1., bruit=6, autre="5a3a18")
    nx, ny = 64, 48
    pts, faces = [], []
    for j in range(ny + 1):
        y = -3.5 + 13.5 * j / ny
        for i in range(nx + 1):
            x = -13.0 + 20.0 * i / nx
            r = sqrt(x*x + max(0., abs(y+.4)-.48)**2)
            bump = min(1., max(0., r-.48)) * (.021*sin(x*2.7 + y*1.9) + .016*cos(x*1.3 - y*3.1))
            if y > 3.2:
                bump += .11 * (y - 3.2)
            pts.append((x, y, bump))
    for j in range(ny):
        for i in range(nx):
            a = j * (nx + 1) + i
            faces.append((a, a + 1, a + nx + 2, a + nx + 1))
    objet("F_sol", pts, faces, m_sol, doux=True)
    lot_h = _Lot(m_herbe)
    for _ in range(2900):
        x, y = rng.uniform(-4.8, 2.2), rng.uniform(-1.6, 4.3)
        if (abs(x) < .48 and y<.45) or (x-.91)**2+(y-1.83)**2 < 1.01 or (x+1.55)**2+(y-.85)**2<.18:
            continue
        a = rng.uniform(0.0, tau)
        h = rng.uniform(.15, .35) if y > .8 else rng.uniform(.075, .18)
        _lame(lot_h, (x, y, -.037), cos(a), sin(a), h, rng.uniform(0.3, 0.6), .011)
    lot_h.build("F_herbes")
    # Les frondes bordent la clairière et dessinent une silhouette sur les troncs.
    sous_bois = Random(2612)
    branches = _Lot(m_feuille2)
    for i in range(76):
        x,y = sous_bois.uniform(-5.8, 1.6),sous_bois.uniform(3.42,5.6)
        h = sous_bois.uniform(.36,1.46)
        tube("Branche basse", (x+.15,y,0.), (x,y,h), .012, m_tronc, fin=.002, n=5)
        for j in range(11):
            a = j*2.39996
            _fronde(branches, (x+.15*j/15.,y,h*(1.-j/15.)), a, .26+.035*j, .1, .028)
    branches.build("F_feuillage")
    lot_f = _Lot(m_foug)
    for x, y, s in [(-1.9, 1.2, 1.0), (-1.2, 2.0, 1.2), (0.6, 1.6, 0.9), (1.9, 1.5, 1.1), (-2.4, 2.6, 1.3), (-0.7, 3.1, 1.1), (1.2, 3.3, 1.2), (2.1, 2.8, 1.0), (-1.5, 3.8, 1.2), (0.2, 2.8, 0.8), (-2.0, 1.7, 0.9), (1.6, 2.4, 0.9), (-0.3, 3.9, 1.0), (2.3, 3.6, 1.1)]:
        if (x-.91)**2+(y-1.83)**2 > 2.65:
            _fougere(lot_f, x, y, .8*s, rng)
    lot_f.build("F_fougeres")
    lot_ls = _Lot(m_feuille_sol)
    for _ in range(315):
        x, y = rng.uniform(-2.8, 2.2), rng.uniform(-1.64, 3.2)
        if abs(x) < .38 and y<.4:
            continue
        a = rng.uniform(0.0, tau)
        w = rng.uniform(.023,.078)
        r = sqrt(x*x + max(0., abs(y+.4)-.48)**2)
        z = .006 + min(1., max(0., r-.48)) * (.021*sin(x*2.7+y*1.9) + .016*cos(x*1.3-y*3.1))
        lot_ls.quad((x+cos(a)*w,y+sin(a)*w,z+.005), (x-sin(a)*w*.42,y+cos(a)*w*.42,z),
                    (x-cos(a)*w,y-sin(a)*w,z+.006), (x+sin(a)*w*.42,y-cos(a)*w*.42,z))
    lot_ls.build("F_feuilles_sol")
    _amanites(rng, m_pied, m_chapeau, m_lamelle, m_tache)
    for _ in range(54):
        x, y = rng.uniform(-3.9, 2.0), rng.uniform(.05, 4.5)
        rayon = rng.uniform(.003,.009)
        ovale("Luciole", (x, y, rng.uniform(.15, 1.5)), (rayon, rayon, rayon), m_vers, n=6, h=3)
    for x, y, s in [(-2.3, 2.4, 1.2), (-1.7, 3.4, 1.4), (1.9, 3.2, 1.3), (0.7, 3.8, 1.5), (-2.8, 1.3, 0.9), (2.4, 2.0, 1.0), (-0.5, 4.0, 1.2), (1.4, 4.2, 1.1)]:
        _arbre(x, y, s, rng, m_tronc, m_feuille if rng.random() < 0.5 else m_feuille2)
    for x, y in [(-3.2, 4.4), (3.0, 4.4), (-1.0, 4.5), (2.2, 4.3)]:
        _arbre(x, y, 1.6, rng, m_loin, m_loin, True)
    for i in range(85):
        x, y = rng.uniform(-11.,4.), rng.uniform(4.6,11.)
        r = rng.uniform(.1,.32)
        tube("Futaie", (x,y,-.05), (x+rng.uniform(-.6,.6),y,6.),r,m_loin,fin=r*.55,n=9)
    _tente(m_tente, m_tente_f, m_duvet, m_metal)
    laiton = mat("F_laiton", "cf8a3d", rug=.36, metal=.7, bruit=13, classe=65)
    tours("Réservoir", (-1.55,.85,.01), [(0.,.0),(.112,.0),(.125,.026),(.123,.074),(.09,.11),(.108,.122),(.0,.125)], laiton)
    for i in range(8):
        a = i*tau/8.
        tube("Montant", (-1.55+.11*cos(a),.85+.11*sin(a),.12),
             (-1.55+.114*cos(a),.85+.114*sin(a),.432), .006, laiton,n=6)
    for z in (.15,.39,.426):
        trait("Cerceau", [(-1.55+.115*cos(i*tau/24),.85+.115*sin(i*tau/24),z) for i in range(24)],.006,laiton,ferme=True)
    tours("lanterne_pied", (-1.55, 0.85, 0.0), [(0.0,-.036), (0.16,-.036), (0.16,0.012), (0.14, 0.03), (0.06, 0.05), (0.0, 0.05)], m_metal, n=18)
    tours("lanterne_verre", (-1.55, 0.85, 0.12), [(0.09, 0.0), (0.11, 0.06), (0.11, 0.24), (0.09, 0.30), (0.0, 0.30)], m_verre, n=14)
    tours("lanterne_chapeau", (-1.55, 0.85, 0.42), [(0.0, 0.0), (0.13, 0.0), (0.09, 0.08), (0.0, 0.12)], m_metal, n=12)
    trait("lanterne_anse", [(-1.55 + .123*cos(pi*i/18), .85, .43+.21*sin(pi*i/18)) for i in range(19)], .011, laiton)
    for cote in (-1., 1.):
        ovale("Rivet", (-1.55+.122*cote,.85,.43), (.02,.019,.019), laiton, n=10,h=5)
    ovale("lanterne_flamme", (-1.55, 0.85, 0.28), (0.04, 0.04, 0.08), m_verre, n=8, h=4)
    for _ in range(12):
        x, y = rng.uniform(-2.6, 2.2), rng.uniform(0.4, 4.2)
        if sqrt(x*x+y*y)<.55 or (x-.91)**2+(y-1.83)**2 < 1.3 or (x+1.55)**2+(y-.85)**2 < .31:
            continue
        ovale("rocher", (x, y, 0.08), (rng.uniform(0.15, 0.35), rng.uniform(0.12, 0.28), rng.uniform(0.1, 0.2)), m_pierre if rng.random() < 0.5 else m_pierre2, rot=(rng.uniform(-0.3, 0.3), rng.uniform(-0.3, 0.3), rng.uniform(0.0, 3.14)), n=10, h=5)
        if rng.random() < 0.6:
            ovale("rocher_mousse", (x, y, 0.22), (0.2, 0.18, 0.06), m_mousse, n=10, h=3)
    trait("bouleau", [(-2.4, 1.9, 0.07), (-1.8, 1.8, 0.09), (-1.2, 1.5, 0.07), (-0.7, 1.55, 0.08)], 0.07, m_tronc, n=8)
    for _ in range(28):
        x, y = rng.uniform(-2.5, 2.0), rng.uniform(0.4, 3.8)
        if (x-.91)**2+(y-1.83)**2 < 1.33:
            continue
        tube("Tige", (x,y,-.042), (x,y,.244), .003, m_herbe, n=4)
        ovale("fleur", (x, y, 0.245), (.024, .024, .014), m_fleur, n=8, h=3)

def plage():
    rng = Random(4815)
    m_sable = mat("P_sable", "d9b57f", rug=1., bruit=9, grain=.006, autre="b8935e")
    m_mer = mat("P_mer", "2a6a8a", rug=.25, bruit=3, classe=60, lueur=.05, jour=.1, autre="1e5068")
    m_tronc = mat("P_palmier", "7a5230", rug=1., bruit=5, grain=.02, autre="5a3a20")
    m_palme = mat("P_palme", "3a7a3a", rug=1., bruit=8, autre="285028", classe=62)
    m_palme2 = mat("P_palme2", "4c8a3f", rug=1., bruit=8, autre="35652e", classe=62)
    m_surf = mat("P_surf", "e84a3a", rug=.5, bruit=2)
    m_surf2 = mat("P_surf2", "f2d13d", rug=.5)
    m_surf3 = mat("P_surf3", "2a7ab0", rug=.5)
    m_radio = mat("P_radio", "3d4d56", rug=.37, bruit=24, autre="25323a")
    m_radio_f = mat("P_radio_face", "fff6dc", rug=.36)
    m_chrome = mat("P_chrome", "d8dde0", rug=.15, metal=.95, classe=65)
    m_bois = mat("P_feu_bois", "5a3a22", rug=1., bruit=5)
    m_braise = mat("P_braise", "92330d", rug=1., lueur=6., jour=0., classe=67, bruit=31, autre="241c18")
    m_flamme = mat("P_flamme", "ff690d", rug=1., lueur=5., jour=0., classe=61)
    m_flamme2 = mat("P_flamme2", "ffd86a", rug=1., lueur=16., jour=0., classe=61)
    m_etinc = mat("P_etincelle", "ffd98a", rug=1., lueur=8., jour=0., classe=61)
    m_coq = mat("P_coquillage", "e8d8c0", rug=.7, bruit=3)
    m_coq2 = mat("P_coquillage2", "d89a8a", rug=.7, bruit=3)
    m_pierre = mat("P_pierre", "7a7e7a", rug=1., bruit=7, autre="585c58")
    m_ilot = mat("P_ilot", "5a5e62", rug=1., bruit=6, autre="42464a")
    m_ilot_s = mat("P_ilot_sable", "c9a96f", rug=1., bruit=8)
    m_noix = mat("P_noix", "6a4520", rug=.9, bruit=4)
    m_etoile = mat("P_etoile", "e08a3a", rug=.9)
    nx, ny = 150, 76
    pts, faces = [], []
    for j in range(ny + 1):
        y = -3.8 + 8.4 * j / ny
        for i in range(nx + 1):
            x = -12.0 + 19.0 * i / nx
            pts.append((x, y, _sable(x,y)))
    for j in range(ny):
        for i in range(nx):
            a = j * (nx + 1) + i
            faces.append((a, a + 1, a + nx + 2, a + nx + 1))
    objet("P_sable", pts, faces, m_sable, doux=True)
    cn, rn = 192, 80
    pts, faces = [], []
    for j in range(rn):
        y = 1. + 79. * (j / (rn - 1)) ** 2.25
        for i in range(cn + 1):
            x = (2.*i/cn-1.) * (10. + y*1.55) - .4*y
            amp = .007 + .035 * min(1., y/18.)
            pts.append((x, y, -.17 + amp * (sin(x*.7 + y*.4) + .5*cos(x*1.6 - y*.55))))
    for j in range(rn - 1):
        for i in range(cn):
            a = j * (cn + 1) + i
            faces.append((a, a + 1, a + cn + 2, a + cn + 1))
    objet("P_mer", pts, faces, m_mer, doux=True)
    for ix, iy, s in [(-20., 22., 1.1), (-1.6, 16., 1.85), (-11., 37., 2.3)]:
        ovale("Îlot", (ix,iy,-.23), (s*1.77,s*.86,s*.29), m_ilot_s,n=36,h=7)
        for k in range(12):
            a = k*tau/12.
            ovale("Roche", (ix+s*1.37*cos(a),iy+.68*s*sin(a),-.14),
                  (.37*s,.24*s,rng.uniform(.18,.38)*s),m_ilot,rot=(.1,.3,a),n=8,h=4)
        for j in range(3):
            _palmier(ix+(j-1)*.79,iy+.25*j,1.25+.59*j,.077,
                     .85*(j-1),m_tronc,m_noix,m_palme,rng,True)
    for x, y in [(-6.4, 6.3), (2.1, 8.6)]:
        for i in range(7):
            ovale("Contrefort", (x+i*.32,y+rng.uniform(-.5,.5),-.22),
                  (.58,.51,rng.uniform(.16,.53)),m_ilot,rot=(.4,.16,i),n=10,h=4)
    _palmier(-3.09,1.09,2.36,.153,.43,m_tronc,m_noix,m_palme,rng)
    _palmier(1.61,1.19,2.09,.127,-.59,m_tronc,m_noix,m_palme,rng)
    _planche(m_surf,m_surf2,m_surf3,m_radio_f)
    # Caisse, membrane, enjoliveur, syntoniseur, trappe, deux bobines et clavier.
    noir = mat("P_membrane", "171a20", rug=.65, bruit=85, grain=.001)
    turquoise = mat("P_cadran", "94ffe3", lueur=.68, jour=.03)
    x, y = .856, .155
    z = _sable(x,y)+.145
    boite("Radio", (x,y,z), (.53,.18,.3), m_radio,bord=.025)
    boite("Bandeau", (x,y-.091,z+.087), (.47,.009,.063), m_radio_f,bord=.003)
    boite("Fréquence", (x,y-.098,z+.088), (.3,.009,.034), turquoise,bord=.003)
    for i in range(31):
        boite("Graduation", (x+(i-15)*.009,y-.104,z+.095), (.002,.003,.017 if i%5==0 else .008),noir)
    boite("Aiguille", (x-.065,y-.106,z+.088),(.006,.003,.034),m_surf)
    for cote in (-1,1):
        sx = x+cote*.158
        tube("Molette", (x+cote*.193,y-.095,z+.087), (x+cote*.193,y-.121,z+.087),.024,m_chrome,n=20)
        tour = (pi/2,0.,0.)
        tours("Haut-parleur",(sx,y-.084,z-.036),[(.0,.012),(.027,.009),(.051,.011),(.068,.021),(.079,.014)],noir,32,tour)
        tours("Cerclage",(sx,y-.084,z-.036),[(.071,.017),(.076,.022),(.084,.018),(.085,0.)],m_chrome,32,tour)
        for j in range(-7,8):
            h = .009*j
            w = sqrt(.075**2-h*h)
            tube("Grille", (sx-w,y-.108,z-.036+h),(sx+w,y-.108,z-.036+h),.0019,m_radio,n=5)
    boite("Trappe", (x,y-.092,z-.045), (.129,.02,.112),noir,bord=.005)
    boite("Cassette", (x,y-.103,z-.044), (.106,.005,.064),m_radio_f)
    for cote in (-1,1):
        tours("Bobine", (x+cote*.026,y-.106,z-.041),[(.006,.001),(.015,.002),(.018,-.001)],noir,16,(pi/2,0.,0.))
    for i in range(6):
        boite("Touche", (x+(i-2.5)*.035,y-.045,z+.153),(.031,.034,.024),m_surf if i==0 else m_radio_f,bord=.004)
    trait("Poignée",[(x-.203,y,z+.121),(x-.203,y,z+.229),(x-.185,y,z+.247),
                     (x+.185,y,z+.247),(x+.203,y,z+.229),(x+.203,y,z+.121)],.012,m_chrome)
    tube("Poignée caoutchouc", (x-.119,y,z+.247),(x+.119,y,z+.247),.017,noir)
    tube("Antenne", (x+.177,y+.063,z+.147),(x+.355,y+.087,z+.581),.005,m_chrome,fin=.0028)
    cx, cy = -1.42, .38
    ovale("Foyer", (cx,cy,.034),(.43,.43,.047), noir, n=28,h=5)
    for k in range(13):
        a = k*tau/13
        x, y = cx+cos(a)*.412, cy+sin(a)*.412
        ovale("Pierres du feu", (x,y,_sable(x,y)+.028),(.086,.099,rng.uniform(.056,.087)),
              m_pierre,rot=(.17,.23,a),n=10,h=5)
    for k in range(9):
        a = k*tau/9
        tube("Bûche", (cx+cos(a)*.33,cy+sin(a)*.33,.066),
             (cx+cos(a+.67)*.061,cy+sin(a+.67)*.061,.18+.055*sin(k*1.3)),.041,m_bois,fin=.029,n=11)
    for _ in range(45):
        a, r = rng.uniform(0,tau), rng.uniform(.035,.29)
        ovale("Braise",(cx+r*cos(a),cy+r*sin(a),.082),(.048,.033,.024),m_braise,rot=(.4,.1,a),n=8,h=4)
    for k in range(14):
        a, r = k*2.39996, sqrt(k/14.)*.2
        _flamme((cx+cos(a)*r,cy+sin(a)*r,.087),rng.uniform(.033,.068),
                (.58-.023*k)*rng.uniform(.74,1.09),m_flamme if k%3 else m_flamme2,a)
    for _ in range(28):
        ovale("Étincelle", (cx+rng.uniform(-.18,.18),cy+rng.uniform(-.12,.12),rng.uniform(.36,.95)),
              (.003,.003,.008),m_etinc,rot=(.08,.29,0.),n=5,h=3)
    lot_g = _Lot(m_palme2)
    for gx,gy in [(-3.,.89),(-3.21,1.38),(1.5,.97),(1.66,.48),(-2.5,.08),(1.25,-.58)]:
        for _ in range(90):
            x,y = gx+rng.uniform(-.26,.26),gy+rng.uniform(-.23,.23)
            a = rng.uniform(0.,tau)
            _lame(lot_g,(x,y,_sable(x,y)-.018),cos(a),sin(a),rng.uniform(.14,.4),rng.uniform(.4,1.3),.012)
    lot_g.build("P_herbes")
    for _ in range(88):
        x, y = rng.uniform(-3.3, 2.), rng.uniform(-1.3, 1.92)
        if (abs(x)<.4 and y<.3) or (x-cx)**2+(y-cy)**2<.32 or (x-.856)**2+(y-.155)**2<.14:
            continue
        r, a = rng.uniform(.015,.052),rng.uniform(.0,tau)
        z = _sable(x,y)
        if rng.random()<.6:
            ovale("Galet",(x,y,z),(r,r*.61,r*.41),m_pierre,rot=(.0,.0,a),n=9,h=4)
        else:
            pts = [(0.,0.,0.)]
            faces = []
            for j in range(1,6):
                for i in range(23):
                    t, b = j/5., (i-11)*.098
                    pts.append((r*t*cos(b),r*t*sin(b),r*t*(.32+.072*cos(i*pi)-.21*t)))
                    u = len(pts)-1
                    if i:
                        faces.append((0,u-1,u) if j==1 else (u-24,u-1,u,u-23))
            objet("Pétoncle",_T(pts,(x,y,z+.002),(.0,.0,a)),faces,m_coq if a<pi else m_coq2)
    for x,y in [(-.62,-.79),(.66,-.62),(-1.29,1.21),(.72,1.56)]:
        z = _sable(x,y)
        for k in range(5):
            a = k*tau/5+.37
            tube("Astérie",(x,y,z+.012),(x+.087*cos(a),y+.087*sin(a),z+.004),.024,m_etoile,fin=.003,n=8)
    for layer in range(3):
        for k in range(4 - layer):
            x = -.867+.079*(k+layer*.5)
            z = .055+.065*layer
            tube("Réserve", (x,.12,z),(x+.105,.614,z-.004),.04,m_bois,n=10)
            tube("Coupe", (x,.12,z),(x-.001,.115,z),.034,m_ilot_s,n=10)


def lumieres(lieu, jour):
    # La lumière vient du foyer ou de la fenêtre. Le reflet dans les yeux
    # et la grande source diffuse gardent les mains lisibles en gros plan.
    cle, ciel, bord = {
        "Foret": ("ffba74", "94bbff", "69e9d3"),
        "Plage": ("ff9958", "a5ceff", "79b0ff"),
        "Cercle": ("ffce93", "bedcff", "afbfff"),
        "Bains": ("afdbff", "c1fff4", "d1e4ff"),
    }[lieu]
    visage = (.0, -.21, .56)
    source("Joue", (-.72, -1.2, .84), "ffdeae" if jour else cle,
           24 if jour else 17, 1.06, visage)
    source("Voûte", (.74, -1.48, 1.54), "f0f7ff" if jour else ciel,
           23 if jour else 12, 1.38, (0., -.26, .32))
    source("Contour", (1.16, .36, 1.13), "fff1cf" if jour else bord,
           22 if jour else 13, .8, visage)
    source("Regard", (.06, -.78, .9), "fff1ce" if jour else cle, .85, .26, visage)
    source("Rebond du sol", (-.12, -.95, .16), "fff0df" if jour else cle,
           1.8 if jour else 1.25, .65, (.0, -.3, .58))
    if lieu == 'Foret':
        source("Éclaircie derrière les arbres", (-2.45, 5.46, 2.), "ffe3bd" if jour else "4c98ff",
               560 if jour else 125, 3., (-1., 3., .8))
        source("Sous-bois", (-2.7, .4, 1.75), "fff5dc" if jour else "98ceff",
               92 if jour else 34, 1.9, (-1.8, 3., .62))
        if jour:
            source("L_foret_soleil", (-3.0, 2.7, 2.8), "ffd8a8", 450, taille=1.2, vers=(0.5, 1.0, 0.3))
            source("L_foret_tente", (1.25, 2.05, 0.6), "ff9a3d", 6)
            source("L_foret_lanterne", (-1.55, 0.85, 0.4), "ffbe5a", 1)
            source("L_foret_remplissage", (0.0, 1.0, 1.2), "f0e8d0", 10)
        else:
            source("L_foret_lune", (-1.5, 2.8, 4.5), "7ca9ff", 330, taille=2.2, vers=(0.0, 0.0, 0.5))
            source("L_foret_tente", (1.25, 2.05, 0.6), "ff9a3d", 18)
            source("L_foret_lanterne", (-1.55, 0.85, 0.4), "ffbe5a", 12)
            source("L_foret_champignons", (-.97,.86,.28), "4eecc6", 1.6, taille=.24)
            source("L_foret_champignons_avant", (.74,-.07,.18), "55bfbe", .8, taille=.2)
            source("L_foret_remplissage", (0.0, 1.0, 1.2), "729cd0", 23)
    elif lieu == 'Plage':
        if jour:
            source("L_plage_soleil", (-3., 5., 1.8), "ffbe6a", 435, taille=1.4, vers=(0.0, .2, 0.0))
            source("L_plage_remplissage", (-2.0, 2.0, 2.0), "ffd8b0", 12)
        else:
            source("L_plage_lune", (-3., 4., 2.8), "8abcff", 180, taille=1.6, vers=(0.0, .2, 0.0))
            source("L_plage_feu", (-1.42, .38, .357), "ff7a2a", 22)
            source("L_plage_brasier", (-1.07, .32, .38), "ff7825", 6, .54, (-.22,-.27,.49))
            source("Reflet du feu", (-1.72, .14, .61), "ff8727", 13, .82, (-2.71,1.2,.87))
            source("L_plage_remplissage", (0.0, 1.0, 1.0), "5a7aa8", 8)
    elif lieu == 'Cercle':
        bougies.eclairage(jour)
    elif lieu == 'Bains':
        salle_eau.eclairage(jour)
