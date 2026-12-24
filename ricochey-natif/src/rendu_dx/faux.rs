//! Faux Direct3D du banc : rien n'est dessiné, chaque appel est écrit dans un
//! flux avec ses arguments et ce qu'il rend. `controles/faux-d3d/faux.h` écrit
//! le même flux devant l'original ; `controles/comparer-rendu-dx.sh` compare.
//!
//! Les objets ont un numéro, donné dans l'ordre des créations. Leurs
//! disparitions sont notées avant l'appel suivant, triées : le flux fixe ainsi
//! entre quels appels un objet est libéré, pas l'ordre dans un même lot.
use super::d3d::*;
use std::cell::{Cell, RefCell};
use std::io::{Read, Write};
use std::path::Path;
use std::rc::Rc;

/// Adaptateur que décrit le faux DXGI.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Adaptateur {
    pub nom: String,
    pub vendeur: u32,
    pub modele: u32,
    pub flags: u32,
    pub luid_bas: u32,
    pub luid_haut: i32,
}
/// Ce que décide le scénario.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Reglages {
    /// Rang de l'appel faillible qui échoue, 0 pour aucun.
    pub panne: i64,
    pub code_panne: Hresult,
    pub sans_materiel: bool,
    pub sans_warp: bool,
    /// Ce que rend `CoInitializeEx`.
    pub statut_com: Hresult,
    /// Un échec de compilation porte un texte.
    pub message_compilation: bool,
    pub niveau: u32,
    /// File DXGI avant tout réglage.
    pub latence: u32,
    /// `SetMaximumFrameLatency` réussit sans effet.
    pub latence_sourde: bool,
    pub adaptateur: Adaptateur,
}
impl Default for Reglages {
    fn default() -> Self {
        Self {
            panne: 0,
            code_panne: E_FAIL,
            sans_materiel: false,
            sans_warp: false,
            statut_com: S_OK,
            message_compilation: true,
            niveau: 0xb000,
            latence: 3,
            latence_sourde: false,
            adaptateur: Adaptateur {
                nom: "Faux adaptateur".into(),
                vendeur: 0x10de,
                modele: 0x1c82,
                flags: 0,
                luid_bas: 0x1234,
                luid_haut: 0,
            },
        }
    }
}

struct Monde {
    flux: Box<dyn Write>,
    suivant: i32,
    vivants: i32,
    de_chaine: i32,
    appels: i64,
    dessins: u32,
    morts: Vec<i32>,
    valeurs: u64,
    taille: u64,
    r: Reglages,
}
impl Monde {
    fn octets(&mut self, p: &[u8]) {
        self.valeurs += 1;
        self.taille += p.len() as u64;
        self.flux.write_all(p).expect("écriture du flux");
    }
    fn e(&mut self, x: i64) {
        self.octets(&(x as i32).to_le_bytes());
    }
    fn reel(&mut self, x: f32) {
        self.octets(&canonique(x.to_bits()).to_le_bytes());
    }
    fn texte(&mut self, t: &str) {
        self.e(t.len() as i64);
        self.octets(t.as_bytes());
    }
    /// Contenu d'un tampon : entier jusqu'à 512 octets, puis longueur et
    /// empreinte FNV-1a de 64 bits. `reels` : NaN ramenés au même.
    fn donnees(&mut self, p: &[u8], reels: bool) {
        let mut v = p.to_vec();
        if reels {
            for mot in v.chunks_exact_mut(4) {
                let b = canonique(u32::from_le_bytes([mot[0], mot[1], mot[2], mot[3]]));
                mot.copy_from_slice(&b.to_le_bytes());
            }
        }
        self.e(v.len() as i64);
        if v.len() <= 512 {
            return self.octets(&v);
        }
        let h = v.iter().fold(0xcbf2_9ce4_8422_2325_u64, |h, &o| {
            (h ^ u64::from(o)).wrapping_mul(0x0100_0000_01b3)
        });
        self.octets(&h.to_le_bytes());
    }
    fn disparitions(&mut self) {
        if self.morts.is_empty() {
            return;
        }
        let mut morts = std::mem::take(&mut self.morts);
        morts.sort_unstable();
        self.octets(&[0xfe]);
        self.e(morts.len() as i64);
        for i in morts {
            self.e(i.into());
        }
    }
    fn appel(&mut self, code: u8) {
        self.disparitions();
        self.octets(&[code]);
    }
    /// Résultat d'un appel faillible, écrit dans le flux.
    fn verdict(&mut self, ordinaire: Hresult) -> Hresult {
        self.appels += 1;
        let hr = if self.appels == self.r.panne {
            self.r.code_panne
        } else {
            ordinaire
        };
        self.e(hr.into());
        hr
    }
    fn reussite(&mut self) -> Result<(), Hresult> {
        let hr = self.verdict(S_OK);
        if echoue(hr) { Err(hr) } else { Ok(()) }
    }
}
/// Un NaN calculé n'a ni signe ni charge fixés : les deux côtés écrivent le
/// même.
fn canonique(bits: u32) -> u32 {
    if bits & 0x7fff_ffff > 0x7f80_0000 {
        0x7fc0_0000
    } else {
        bits
    }
}
/// Suite d'octets des fausses images : xorshift de 32 bits, six bits gardés.
struct Suite(u32);
impl Suite {
    fn nouvelle(graine: u32) -> Self {
        Self(graine | 1)
    }
    fn suivant(&mut self) -> u8 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 17;
        self.0 ^= self.0 << 5;
        (self.0 >> 24) as u8 & 0x3f
    }
}
fn empreinte(t: &str) -> u32 {
    t.bytes().fold(0x811c_9dc5, |h, c| {
        (h ^ u32::from(c)).wrapping_mul(0x0100_0193)
    })
}
fn feuille(chemin: &Path) -> String {
    chemin
        .file_name()
        .map(|n| n.to_string_lossy().into_owned())
        .unwrap_or_default()
}

struct Corps {
    id: i32,
    de_chaine: bool,
    monde: Rc<RefCell<Monde>>,
    /// Taille d'un tampon.
    octets: Cell<u32>,
    desc: Cell<DescTexture>,
    /// Dimensions d'une image de WIC.
    w: Cell<u32>,
    h: Cell<u32>,
    graine: Cell<u32>,
    /// File DXGI de l'appareil, partagée par ses interfaces.
    file: Rc<Cell<u32>>,
}
impl Drop for Corps {
    fn drop(&mut self) {
        // Aucun objet n'est lâché pendant un appel du faux.
        if let Ok(mut m) = self.monde.try_borrow_mut() {
            m.morts.push(self.id);
            m.vivants -= 1;
            if self.de_chaine {
                m.de_chaine -= 1;
            }
        }
    }
}
/// Référence à un faux objet COM.
#[derive(Clone)]
pub struct Objet(Rc<Corps>);
fn numero(o: Option<&Objet>) -> i64 {
    o.map_or(0, |o| o.0.id.into())
}

/// Le faux système. Ses copies partagent le même flux.
#[derive(Clone)]
pub struct Faux(Rc<RefCell<Monde>>);
impl Faux {
    pub fn nouveau(flux: Box<dyn Write>) -> Self {
        Self(Rc::new(RefCell::new(Monde {
            flux,
            suivant: 1,
            vivants: 0,
            de_chaine: 0,
            appels: 0,
            dessins: 0,
            morts: Vec::new(),
            valeurs: 0,
            taille: 0,
            r: Reglages::default(),
        })))
    }
    fn m(&self) -> std::cell::RefMut<'_, Monde> {
        self.0.borrow_mut()
    }
    fn naitre(&self, m: &mut Monde, de_chaine: bool) -> Objet {
        let id = m.suivant;
        m.suivant += 1;
        m.vivants += 1;
        if de_chaine {
            m.de_chaine += 1;
        }
        m.e(id.into());
        Objet(Rc::new(Corps {
            id,
            de_chaine,
            monde: self.0.clone(),
            octets: Cell::new(0),
            desc: Cell::default(),
            w: Cell::new(0),
            h: Cell::new(0),
            graine: Cell::new(0),
            file: Rc::default(),
        }))
    }
    fn creer(&self, m: &mut Monde, de_chaine: bool) -> Result<Objet, Hresult> {
        m.reussite()?;
        Ok(self.naitre(m, de_chaine))
    }
    fn numeros(m: &mut Monde, objets: &[Option<&Objet>]) {
        m.e(objets.len() as i64);
        for o in objets {
            m.e(numero(*o));
        }
    }
    fn un(&self, code: u8, o: Option<&Objet>) {
        let mut m = self.m();
        m.appel(code);
        m.e(numero(o));
    }
    fn liste(&self, code: u8, debut: u32, objets: &[Option<&Objet>]) {
        let mut m = self.m();
        m.appel(code);
        m.e(debut.into());
        Self::numeros(&mut m, objets);
    }
    fn outil(&self, code: u8, parent: &Objet) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(code);
        m.e(parent.0.id.into());
        self.creer(&mut m, false)
    }

    // --- Ce dont se sert le banc -----------------------------------------
    /// Écrit dans le flux, entre deux appels, une valeur du banc.
    pub fn ecrire(&self, p: &[u8]) {
        self.m().octets(p);
    }
    pub fn regler(&self, f: impl FnOnce(&mut Reglages)) {
        f(&mut self.m().r);
    }
    /// Appels faillibles faits jusqu'ici.
    pub fn appels(&self) -> i64 {
        self.m().appels
    }
    pub fn remettre_appels(&self) {
        self.m().appels = 0;
    }
    /// Note les disparitions en attente et rend le nombre d'objets vivants.
    pub fn vivants(&self) -> i32 {
        let mut m = self.m();
        m.disparitions();
        m.vivants
    }
    /// Nombre de valeurs et d'octets écrits.
    pub fn bilan(&self) -> (u64, u64) {
        let mut m = self.m();
        m.flux.flush().expect("écriture du flux");
        (m.valeurs, m.taille)
    }
}

const IID_TEXTURE: i64 = 1;
const IID_DXGI: i64 = 2;
const IID_DXGI1: i64 = 3;
const IID_ADAPTATEUR1: i64 = 5;
const IID_CODEC: i64 = 6;
const CLSID_CODEC: i64 = 1;
const FORMAT_RGBA: i64 = 2;

impl Direct3d for Faux {
    type Gpu = Objet;
    type Commandes = Objet;
    type Chaine = Objet;
    type Code = Objet;
    type Sommet = Objet;
    type Pixel = Objet;
    type Disposition = Objet;
    type Raster = Objet;
    type Tampon = Objet;
    type EtatProfondeur = Objet;
    type Melange = Objet;
    type Filtre = Objet;
    type Texture = Objet;
    type VueCible = Objet;
    type VueSource = Objet;
    type VueProfondeur = Objet;
    type Dxgi = Objet;
    type Adaptateur = Objet;
    type Adaptateur1 = Objet;
    type Codec = Objet;
    type Decodeur = Objet;
    type Image = Objet;
    type Echelle = Objet;
    type Convertisseur = Objet;

    fn creer_appareil(
        &self,
        pilote: u32,
        niveaux: &[u32],
        chaine: Option<&DescChaine>,
    ) -> Result<Appareil<Self>, Hresult> {
        let mut m = self.m();
        m.appel(1);
        for x in [0, pilote.into(), 0, 0, niveaux.len() as i64] {
            m.e(x);
        }
        for n in niveaux {
            m.e((*n).into());
        }
        m.e(D3D11_SDK_VERSION.into());
        m.e(0);
        m.e(chaine.is_some().into());
        if let Some(d) = chaine {
            #[rustfmt::skip]
            let champs = [0, 0, 0, 0, d.format, 0, 0, d.echantillons, 0, d.usage, d.tampons,
                (d.fenetre != 0).into(), d.fenetree.into(), d.echange, 0];
            for x in champs {
                m.e(x.into());
            }
        }
        let absent = if pilote == D3D_DRIVER_TYPE_HARDWARE {
            m.r.sans_materiel
        } else {
            m.r.sans_warp
        };
        let hr = m.verdict(if absent { DXGI_ERROR_UNSUPPORTED } else { S_OK });
        if echoue(hr) {
            return Err(hr);
        }
        let gpu = self.naitre(&mut m, false);
        gpu.0.file.set(m.r.latence);
        let commandes = self.naitre(&mut m, false);
        let chaine = chaine.map(|_| self.naitre(&mut m, false));
        Ok(Appareil {
            gpu,
            commandes,
            chaine,
        })
    }
    fn compiler(
        &self,
        _source: &str,
        fichier: &str,
        options: &[(&str, &str)],
        entree: &str,
        profil: &str,
        drapeaux: u32,
    ) -> Result<Objet, EchecCompilation> {
        let mut m = self.m();
        m.appel(2);
        m.texte(fichier);
        m.e(options.len() as i64);
        for (nom, valeur) in options {
            m.texte(nom);
            m.texte(valeur);
        }
        m.e(0);
        m.texte(entree);
        m.texte(profil);
        m.e(drapeaux.into());
        m.e(0);
        let code = m.verdict(S_OK);
        if !echoue(code) {
            return Ok(self.naitre(&mut m, false));
        }
        let avec = m.r.message_compilation;
        m.e(avec.into());
        // Le texte vit dans un objet, lâché avant l'appel suivant.
        let message = avec.then(|| {
            let id = m.suivant;
            m.suivant += 1;
            m.e(id.into());
            m.morts.push(id);
            format!("faux fxc : {entree} refuse").into_bytes()
        });
        Err(EchecCompilation { code, message })
    }
    fn create_vertex_shader(&self, _: &Objet, code: &Objet) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(3);
        m.e(code.0.id.into());
        m.e(0);
        self.creer(&mut m, false)
    }
    fn create_pixel_shader(&self, _: &Objet, code: &Objet) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(4);
        m.e(code.0.id.into());
        m.e(0);
        self.creer(&mut m, false)
    }
    fn create_input_layout(
        &self,
        _: &Objet,
        elements: &[Element],
        code: &Objet,
    ) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(5);
        m.e(elements.len() as i64);
        for x in elements {
            m.texte(x.semantique);
            for v in [x.rang, x.format, x.entree, x.position, x.classe, x.pas] {
                m.e(v.into());
            }
        }
        m.e(code.0.id.into());
        self.creer(&mut m, false)
    }
    fn create_rasterizer_state(&self, _: &Objet, d: &DescRaster) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(6);
        for x in [d.remplissage, d.rejet, 0, 0] {
            m.e(x.into());
        }
        m.reel(0.);
        m.reel(0.);
        for x in [d.decoupe_profondeur.into(), 0, 0, 0] {
            m.e(x);
        }
        self.creer(&mut m, false)
    }
    fn create_buffer(
        &self,
        _: &Objet,
        d: &DescTampon,
        initial: Option<&[u8]>,
    ) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(7);
        for x in [d.octets, d.usage, d.liaisons, 0, 0, 0] {
            m.e(x.into());
        }
        m.e(initial.is_some().into());
        if let Some(p) = initial {
            m.donnees(&p[..p.len().min(d.octets as usize)], true);
            m.e(0);
            m.e(0);
        }
        let o = self.creer(&mut m, false)?;
        o.0.octets.set(d.octets);
        Ok(o)
    }
    fn create_depth_stencil_state(&self, _: &Objet, d: &DescProfondeur) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(8);
        for x in [d.active.into(), d.ecriture, d.comparaison] {
            m.e(x.into());
        }
        for _ in 0..11 {
            m.e(0);
        }
        self.creer(&mut m, false)
    }
    fn create_blend_state(&self, _: &Objet, d: &DescMelange) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(9);
        m.e(0);
        m.e(0);
        #[rustfmt::skip]
        let cible = [d.actif.into(), d.source, d.destination, d.operation, d.source_alpha, d.destination_alpha,
            d.operation_alpha, d.masque.into()];
        for x in cible {
            m.e(x.into());
        }
        for _ in 0..56 {
            m.e(0);
        }
        self.creer(&mut m, false)
    }
    fn create_sampler_state(&self, _: &Objet, d: &DescFiltre) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(10);
        for x in [d.filtre, d.u, d.v, d.w] {
            m.e(x.into());
        }
        m.reel(0.);
        m.e(d.anisotropie.into());
        m.e(d.comparaison.into());
        for _ in 0..5 {
            m.reel(0.);
        }
        m.reel(d.niveau_max);
        self.creer(&mut m, false)
    }
    fn create_texture_2d(&self, _: &Objet, d: &DescTexture) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(11);
        #[rustfmt::skip]
        let champs = [d.largeur, d.hauteur, d.niveaux, d.tranches, d.format, d.echantillons, d.qualite, d.usage,
            d.liaisons, d.acces, d.divers, 0];
        for x in champs {
            m.e(x.into());
        }
        let o = self.creer(&mut m, false)?;
        o.0.desc.set(*d);
        Ok(o)
    }
    fn create_render_target_view(
        &self,
        _: &Objet,
        texture: &Objet,
        d: Option<&DescVueCible>,
    ) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(12);
        m.e(texture.0.id.into());
        if let Some(d) = d {
            for x in [d.format, d.dimension, 0] {
                m.e(x.into());
            }
        }
        m.e(d.is_some().into());
        self.creer(&mut m, texture.0.de_chaine)
    }
    fn create_shader_resource_view(&self, _: &Objet, texture: &Objet) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(13);
        m.e(texture.0.id.into());
        m.e(0);
        self.creer(&mut m, texture.0.de_chaine)
    }
    fn create_depth_stencil_view(&self, _: &Objet, texture: &Objet) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(14);
        m.e(texture.0.id.into());
        m.e(0);
        self.creer(&mut m, texture.0.de_chaine)
    }
    fn get_feature_level(&self, gpu: &Objet) -> u32 {
        self.un(65, Some(gpu));
        self.m().r.niveau
    }

    fn update_buffer(&self, _: &Objet, tampon: &Objet, donnees: &[u8]) {
        let mut m = self.m();
        m.appel(20);
        for x in [tampon.0.id.into(), 0, 0] {
            m.e(x);
        }
        m.donnees(
            &donnees[..donnees.len().min(tampon.0.octets.get() as usize)],
            true,
        );
        m.e(0);
        m.e(0);
    }
    fn update_texture(&self, _: &Objet, texture: &Objet, donnees: &[u8], pas: u32) {
        let mut m = self.m();
        m.appel(20);
        for x in [texture.0.id.into(), 0, 0] {
            m.e(x);
        }
        let n = pas as usize * texture.0.desc.get().hauteur as usize;
        m.donnees(&donnees[..donnees.len().min(n)], false);
        m.e(pas.into());
        m.e(0);
    }
    fn generate_mips(&self, _: &Objet, vue: Option<&Objet>) {
        self.un(21, vue);
    }
    fn om_set_render_targets(&self, _: &Objet, cibles: &[Option<&Objet>], z: Option<&Objet>) {
        let mut m = self.m();
        m.appel(22);
        Self::numeros(&mut m, cibles);
        m.e(numero(z));
    }
    fn ps_set_shader_resources(&self, _: &Objet, debut: u32, vues: &[Option<&Objet>]) {
        self.liste(23, debut, vues);
    }
    fn rs_set_state(&self, _: &Objet, etat: Option<&Objet>) {
        self.un(24, etat);
    }
    fn ia_set_input_layout(&self, _: &Objet, d: Option<&Objet>) {
        self.un(25, d);
    }
    fn ia_set_primitive_topology(&self, _: &Objet, topologie: u32) {
        let mut m = self.m();
        m.appel(26);
        m.e(topologie.into());
    }
    fn vs_set_shader(&self, _: &Objet, programme: Option<&Objet>) {
        let mut m = self.m();
        m.appel(27);
        for x in [numero(programme), 0, 0] {
            m.e(x);
        }
    }
    fn ps_set_shader(&self, _: &Objet, programme: Option<&Objet>) {
        let mut m = self.m();
        m.appel(28);
        for x in [numero(programme), 0, 0] {
            m.e(x);
        }
    }
    fn vs_set_constant_buffers(&self, _: &Objet, debut: u32, tampons: &[Option<&Objet>]) {
        self.liste(29, debut, tampons);
    }
    fn ps_set_constant_buffers(&self, _: &Objet, debut: u32, tampons: &[Option<&Objet>]) {
        self.liste(30, debut, tampons);
    }
    fn ps_set_samplers(&self, _: &Objet, debut: u32, filtres: &[Option<&Objet>]) {
        self.liste(31, debut, filtres);
    }
    fn om_set_depth_stencil_state(&self, _: &Objet, etat: Option<&Objet>, reference: u32) {
        let mut m = self.m();
        m.appel(32);
        m.e(numero(etat));
        m.e(reference.into());
    }
    fn om_set_blend_state(&self, _: &Objet, etat: Option<&Objet>, masque: u32) {
        let mut m = self.m();
        m.appel(33);
        for x in [numero(etat), 0, masque.into()] {
            m.e(x);
        }
    }
    fn ia_set_vertex_buffers(&self, _: &Objet, tampon: Option<&Objet>, pas: u32, position: u32) {
        let mut m = self.m();
        m.appel(34);
        for x in [0, 1, numero(tampon), pas.into(), position.into()] {
            m.e(x);
        }
    }
    fn draw(&self, _: &Objet, sommets: u32, debut: u32) {
        let mut m = self.m();
        m.appel(35);
        m.e(sommets.into());
        m.e(debut.into());
        m.dessins = m.dessins.wrapping_add(1);
    }
    fn rs_set_viewports(&self, _: &Objet, cadres: &[Cadre]) {
        let mut m = self.m();
        m.appel(36);
        m.e(cadres.len() as i64);
        for v in cadres {
            for x in [v.x, v.y, v.largeur, v.hauteur, v.proche, v.loin] {
                m.reel(x);
            }
        }
    }
    fn clear_render_target_view(&self, _: &Objet, vue: Option<&Objet>, couleur: [f32; 4]) {
        let mut m = self.m();
        m.appel(37);
        m.e(numero(vue));
        for x in couleur {
            m.reel(x);
        }
    }
    fn clear_depth_stencil_view(
        &self,
        _: &Objet,
        vue: Option<&Objet>,
        drapeaux: u32,
        profondeur: f32,
        gabarit: u8,
    ) {
        let mut m = self.m();
        m.appel(38);
        m.e(numero(vue));
        m.e(drapeaux.into());
        m.reel(profondeur);
        m.e(gabarit.into());
    }
    /// L'image copiée dépend du nombre de dessins faits jusque-là.
    fn copy_resource(&self, _: &Objet, vers: &Objet, de: &Objet) {
        let mut m = self.m();
        m.appel(39);
        m.e(vers.0.id.into());
        m.e(de.0.id.into());
        vers.0.graine.set(m.dessins);
    }
    fn map(
        &self,
        _: &Objet,
        texture: &Objet,
        mode: u32,
        lire: &mut dyn FnMut(&[u8], u32),
    ) -> Result<(), Hresult> {
        let d = texture.0.desc.get();
        let (w, h) = (d.largeur, d.hauteur);
        let pas = ((w.wrapping_mul(4).wrapping_add(15)) & !15).wrapping_add(16);
        {
            let mut m = self.m();
            m.appel(40);
            for x in [texture.0.id.into(), 0, mode.into(), 0] {
                m.e(x);
            }
            m.reussite()?;
        }
        let mut pixels = vec![0; pas as usize * h as usize];
        let graine = texture.0.graine.get().wrapping_mul(2_654_435_761);
        let mut suite = Suite::nouvelle(graine.wrapping_add(w.wrapping_mul(40503)).wrapping_add(h));
        for ligne in pixels.chunks_exact_mut(pas as usize) {
            for o in &mut ligne[..w as usize * 4] {
                *o = suite.suivant();
            }
        }
        lire(&pixels, pas);
        let mut m = self.m();
        m.appel(41);
        m.e(texture.0.id.into());
        m.e(0);
        Ok(())
    }
    fn get_desc(&self, texture: &Objet) -> DescTexture {
        self.un(53, Some(texture));
        texture.0.desc.get()
    }

    /// Windows refuse de changer la taille tant qu'un tampon ou une vue vit :
    /// le flux en porte le nombre.
    fn resize_buffers(&self, chaine: &Objet, largeur: u32, hauteur: u32) -> Result<(), Hresult> {
        let mut m = self.m();
        m.appel(50);
        let vivants = m.de_chaine.into();
        for x in [
            chaine.0.id.into(),
            0,
            largeur.into(),
            hauteur.into(),
            0,
            0,
            vivants,
        ] {
            m.e(x);
        }
        m.reussite()?;
        chaine.0.w.set(largeur);
        chaine.0.h.set(hauteur);
        Ok(())
    }
    fn get_buffer(&self, chaine: &Objet, rang: u32) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(51);
        for x in [chaine.0.id.into(), rang.into(), IID_TEXTURE] {
            m.e(x);
        }
        let o = self.creer(&mut m, true)?;
        o.0.desc.set(DescTexture {
            largeur: chaine.0.w.get(),
            hauteur: chaine.0.h.get(),
            niveaux: 1,
            tranches: 1,
            format: DXGI_FORMAT_R8G8B8A8_UNORM,
            echantillons: 1,
            usage: D3D11_USAGE_DEFAULT,
            liaisons: D3D11_BIND_RENDER_TARGET,
            ..Default::default()
        });
        Ok(o)
    }
    fn present(&self, chaine: &Objet, intervalle: u32, drapeaux: u32) -> Result<(), Hresult> {
        let mut m = self.m();
        m.appel(52);
        for x in [chaine.0.id.into(), intervalle.into(), drapeaux.into()] {
            m.e(x);
        }
        m.reussite()
    }

    fn dxgi(&self, gpu: &Objet, interface: InterfaceDxgi) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(60);
        m.e(gpu.0.id.into());
        m.e(if interface == InterfaceDxgi::Un {
            IID_DXGI1
        } else {
            IID_DXGI
        });
        let mut o = self.creer(&mut m, false)?;
        if let Some(corps) = Rc::get_mut(&mut o.0) {
            corps.file = gpu.0.file.clone();
        }
        Ok(o)
    }
    fn set_maximum_frame_latency(&self, dxgi: &Objet, images: u32) -> Result<(), Hresult> {
        let mut m = self.m();
        m.appel(61);
        m.e(dxgi.0.id.into());
        m.e(images.into());
        m.reussite()?;
        if !m.r.latence_sourde {
            dxgi.0.file.set(images);
        }
        Ok(())
    }
    fn get_maximum_frame_latency(&self, dxgi: &Objet) -> Result<u32, Hresult> {
        let mut m = self.m();
        m.appel(62);
        m.e(dxgi.0.id.into());
        m.reussite()?;
        let n = dxgi.0.file.get();
        m.e(n.into());
        Ok(n)
    }
    fn get_adapter(&self, dxgi: &Objet) -> Result<Objet, Hresult> {
        self.outil(63, dxgi)
    }
    fn adaptateur1(&self, a: &Objet) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(60);
        m.e(a.0.id.into());
        m.e(IID_ADAPTATEUR1);
        self.creer(&mut m, false)
    }
    fn get_desc1(&self, a: &Objet) -> Result<DescAdaptateur, Hresult> {
        let mut m = self.m();
        m.appel(64);
        m.e(a.0.id.into());
        m.reussite()?;
        let r = &m.r.adaptateur;
        let mut description = [0; 128];
        for (place, unite) in description.iter_mut().take(127).zip(r.nom.encode_utf16()) {
            *place = unite;
        }
        Ok(DescAdaptateur {
            description,
            vendeur: r.vendeur,
            modele: r.modele,
            luid_bas: r.luid_bas,
            luid_haut: r.luid_haut,
            flags: r.flags,
        })
    }

    fn co_initialize_ex(&self, modele: u32) -> Hresult {
        let mut m = self.m();
        m.appel(70);
        m.e(0);
        m.e(modele.into());
        let ordinaire = m.r.statut_com;
        m.verdict(ordinaire)
    }
    fn co_uninitialize(&self) {
        self.m().appel(71);
    }
    fn creer_codec(&self) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(72);
        for x in [CLSID_CODEC, 0, CLSCTX_INPROC_SERVER.into(), IID_CODEC] {
            m.e(x);
        }
        self.creer(&mut m, false)
    }
    /// Seul l'en-tête du PNG est lu : la taille est la vraie, les pixels sont
    /// faux.
    fn create_decoder_from_filename(
        &self,
        codec: &Objet,
        fichier: &Path,
        acces: u32,
        options: u32,
    ) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(73);
        m.e(codec.0.id.into());
        let nom = feuille(fichier);
        m.texte(&nom);
        for x in [0, acces.into(), options.into()] {
            m.e(x);
        }
        let mut t = [0; 24];
        let lisible = std::fs::File::open(fichier)
            .and_then(|mut f| f.read_exact(&mut t))
            .is_ok();
        let hr = m.verdict(if lisible {
            S_OK
        } else {
            0x8007_0002_u32 as i32
        });
        if echoue(hr) {
            return Err(hr);
        }
        let o = self.naitre(&mut m, false);
        let mot = |i: usize| u32::from_be_bytes([t[i], t[i + 1], t[i + 2], t[i + 3]]);
        o.0.w.set(mot(16));
        o.0.h.set(mot(20));
        o.0.graine.set(empreinte(&nom));
        Ok(o)
    }
    fn get_frame(&self, decodeur: &Objet, rang: u32) -> Result<Objet, Hresult> {
        let mut m = self.m();
        m.appel(74);
        m.e(decodeur.0.id.into());
        m.e(rang.into());
        let o = self.creer(&mut m, false)?;
        o.0.w.set(decodeur.0.w.get());
        o.0.h.set(decodeur.0.h.get());
        o.0.graine.set(decodeur.0.graine.get());
        Ok(o)
    }
    fn get_size(&self, image: &Objet) -> Result<(u32, u32), Hresult> {
        let mut m = self.m();
        m.appel(75);
        m.e(image.0.id.into());
        m.reussite()?;
        let (w, h) = (image.0.w.get(), image.0.h.get());
        m.e(w.into());
        m.e(h.into());
        Ok((w, h))
    }
    fn create_bitmap_scaler(&self, codec: &Objet) -> Result<Objet, Hresult> {
        self.outil(76, codec)
    }
    fn initialiser_echelle(
        &self,
        echelle: &Objet,
        source: &Objet,
        largeur: u32,
        hauteur: u32,
        mode: u32,
    ) -> Result<(), Hresult> {
        let mut m = self.m();
        m.appel(77);
        #[rustfmt::skip]
        let champs = [echelle.0.id.into(), source.0.id.into(), largeur.into(), hauteur.into(), mode.into()];
        for x in champs {
            m.e(x);
        }
        m.reussite()?;
        echelle.0.w.set(largeur);
        echelle.0.h.set(hauteur);
        echelle.0.graine.set(source.0.graine.get());
        Ok(())
    }
    fn create_format_converter(&self, codec: &Objet) -> Result<Objet, Hresult> {
        self.outil(78, codec)
    }
    fn initialiser_convertisseur(
        &self,
        convertisseur: &Objet,
        source: SourceWic<'_, Self>,
        trame: u32,
        palette: u32,
    ) -> Result<(), Hresult> {
        let (SourceWic::Image(source) | SourceWic::Echelle(source)) = source;
        let mut m = self.m();
        m.appel(79);
        #[rustfmt::skip]
        let champs = [convertisseur.0.id.into(), source.0.id.into(), FORMAT_RGBA, trame.into(), 0, 0, palette.into()];
        for x in champs {
            m.e(x);
        }
        m.reussite()?;
        convertisseur.0.w.set(source.0.w.get());
        convertisseur.0.h.set(source.0.h.get());
        convertisseur.0.graine.set(source.0.graine.get());
        Ok(())
    }
    fn copy_pixels(
        &self,
        convertisseur: &Objet,
        pas: u32,
        sortie: &mut [u8],
    ) -> Result<(), Hresult> {
        let mut m = self.m();
        m.appel(80);
        for x in [
            convertisseur.0.id.into(),
            0,
            pas.into(),
            sortie.len() as i64,
        ] {
            m.e(x);
        }
        m.reussite()?;
        let (w, h) = (convertisseur.0.w.get(), convertisseur.0.h.get());
        let graine = convertisseur.0.graine.get() ^ w.wrapping_mul(65537).wrapping_add(h);
        let mut suite = Suite::nouvelle(graine);
        for o in sortie {
            *o = suite.suivant();
        }
        Ok(())
    }
}
