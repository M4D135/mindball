//! Moteur de rendu : cibles HDR, maillages des portes et encodage des passes
//! d'une image dans un tampon de commandes.
use super::image::Capture;
use super::passes::{
    self, Maillage, Passe, Preparation, Profondeur, Programme, exposition, panneau, reglage,
    taille_tableau,
};
use super::ressources::{
    Appareil, Cartes, File, Maillages, Memoire, Profondeurs, Programmes, Ressources, Resultat,
    Tampon, Texture, remplir, tampon, texture,
};
use super::{Image, Jeu, Options};
use ferro_rendu::PLEIN_ECRAN;
use ferro_rendu::V4;
use ferro_rendu::metal::{Encodeur, cible_simple, constantes, couleur, dupliquer};
use objc2::Message;
use objc2::rc::{Retained, autoreleasepool};
use objc2::runtime::ProtocolObject;
use objc2_metal::*;
use ricochey::decors::Pose;
use ricochey::maillage;
use ricochey::scene::PorteActive;
use ricochey::types::Trou;
use std::collections::BTreeMap;
use std::path::Path;

type Commandes = ProtocolObject<dyn MTLCommandBuffer>;

/// Tableau de bord, peint par l'hôte au-dessus de la scène.
pub trait Tableau {
    /// Peint l'image de `largeur` × `hauteur` points et rend la texture qui
    /// la porte (voir [`envoyer`]).
    fn peindre(
        &mut self,
        gpu: &Appareil,
        largeur: i32,
        hauteur: i32,
    ) -> Resultat<Retained<Texture>>;
}
/// Envoie l'image du tableau, en BGRA prémultiplié, dans sa texture.
pub fn envoyer(t: &Texture, octets: &[u8]) -> bool {
    remplir(t, octets, t.width() * 4)
}

/// Où va l'image finale.
pub enum Cible<'a> {
    /// Textures du moteur, préparées par [`Moteur::hors_ecran`] : le moteur
    /// attend la fin des commandes.
    HorsEcran,
    /// Image de la fenêtre et sa profondeur de même taille, présentée à la
    /// fin des commandes.
    Ecran {
        couleur: &'a Texture,
        profondeur: &'a Texture,
        image: &'a ProtocolObject<dyn MTLDrawable>,
    },
}

/// Maillage d'une porte, refait quand ses ouvertures changent.
#[derive(Default)]
struct PorteGpu {
    tampon: Option<Tampon>,
    largeur: f32,
    hauteur: f32,
    epaisseur: f32,
    trous: Vec<Trou>,
    dense: bool,
}
impl PorteGpu {
    fn meme(&self, p: &PorteActive) -> bool {
        self.tampon.is_some()
            && self.largeur == p.largeur
            && self.hauteur == p.hauteur
            && self.epaisseur == p.epaisseur
            && self.trous.len() == p.trous.len()
            && self.trous.iter().zip(&p.trous).all(|(a, b)| {
                a.x == b.x
                    && a.y == b.y
                    && a.largeur == b.largeur
                    && a.hauteur == b.hauteur
                    && a.forme == b.forme
                    && a.rotation == b.rotation
            })
    }
}

#[derive(Default)]
struct Cibles {
    scene: Option<Retained<Texture>>,
    halo: Option<Retained<Texture>>,
    multi: Option<Retained<Texture>>,
    multi_z: Option<Retained<Texture>>,
    reflet: Option<Retained<Texture>>,
    reflet_z: Option<Retained<Texture>>,
    hors_ecran: Option<[Retained<Texture>; 2]>,
}

pub struct Moteur {
    gpu: Retained<Appareil>,
    file: Retained<File>,
    options: Options,
    ressources: Ressources,
    cibles: Cibles,
    portes: BTreeMap<i32, PorteGpu>,
    dernier_secteur: i32,
    /// Commandes soumises dont la fin n'a pas encore été constatée.
    en_vol: Vec<Retained<Commandes>>,
}

/// Termine la passe à la sortie du bloc, même sur une erreur.
struct Fin<'a>(&'a Encodeur);
impl Drop for Fin<'_> {
    fn drop(&mut self) {
        self.0.endEncoding();
    }
}
fn textures(enc: &Encodeur, premiere: usize, images: &[&Texture]) {
    for (i, t) in images.iter().enumerate() {
        // SAFETY: textures 2D vivantes, aux registres du fragment.
        unsafe { enc.setFragmentTexture_atIndex(Some(*t), premiere + i) }
    }
}
fn triangles(enc: &Encodeur, nombre: usize) {
    // SAFETY: le maillage lié, ou les six sommets calculés d'un plein écran,
    // couvrent `nombre` sommets.
    unsafe { enc.drawPrimitives_vertexStart_vertexCount(MTLPrimitiveType::Triangle, 0, nombre) }
}

/// Passe du tunnel en cours d'encodage.
struct PasseMetal<'a> {
    enc: &'a Encodeur,
    gpu: &'a Appareil,
    programmes: &'a Programmes,
    profondeurs: &'a Profondeurs,
    maillages: &'a Maillages,
    portes: &'a mut BTreeMap<i32, PorteGpu>,
    cartes: [&'a Cartes; 2],
    miroir: bool,
    /// Clé de la porte préparée par le dernier appel à `porte`.
    porte: Option<i32>,
    nombre: usize,
    erreur: Option<String>,
}
impl PasseMetal<'_> {
    fn lier(&mut self, t: Option<(&Memoire, usize)>) {
        self.nombre = 0;
        if let Some((sommets, nombre)) = t {
            // SAFETY: tampon vivant jusqu'à la fin des commandes.
            unsafe { self.enc.setVertexBuffer_offset_atIndex(Some(sommets), 0, 0) }
            self.nombre = nombre;
        }
    }
}
impl Passe for PasseMetal<'_> {
    fn programme(&mut self, p: Programme) {
        let g = self.programmes;
        let paire = match p {
            Programme::Rendu => &g.rendu,
            Programme::Transparent => &g.transparent,
            Programme::Masque => &g.masque,
            Programme::Matiere(m) => g
                .matieres
                .as_ref()
                .and_then(|v| v.get(m))
                .unwrap_or(&g.rendu),
        };
        self.enc.setRenderPipelineState(if self.miroir {
            &paire.miroir
        } else {
            &paire.scene
        });
    }
    fn profondeur(&mut self, p: Profondeur) {
        let d = self.profondeurs;
        self.enc.setDepthStencilState(Some(match p {
            Profondeur::Ecrite => &d.ecrite,
            Profondeur::Egale => &d.egale,
            Profondeur::Verre => &d.verre,
        }));
    }
    fn cartes(&mut self, secteur: i32) {
        let c = self.cartes[usize::from(secteur != 0)];
        textures(self.enc, 0, &[&c[0], &c[1], &c[2]]);
    }
    fn porte(&mut self, _: usize, p: &PorteActive, dense: bool) -> bool {
        self.porte = None;
        let g = self.portes.entry(p.cle).or_default();
        if g.dense != dense || !g.meme(p) {
            let trous: Vec<_> = p.trous.iter().map(Into::into).collect();
            let mut sommets = maillage::maillage(p.largeur, p.hauteur, p.epaisseur, &trous);
            if dense {
                sommets = ricochey::decors::relief_porte::densifier(&sommets);
            }
            if sommets.is_empty() {
                return false;
            }
            match tampon(self.gpu, &sommets, "Tampon de porte indisponible") {
                Ok(t) => g.tampon = Some(t),
                Err(e) => {
                    self.erreur.get_or_insert(e);
                    return false;
                }
            }
            (g.largeur, g.hauteur, g.epaisseur) = (p.largeur, p.hauteur, p.epaisseur);
            g.trous = p.trous.clone();
            g.dense = dense;
        }
        self.porte = Some(p.cle);
        true
    }
    fn maillage(&mut self, m: Maillage) {
        let g = self.maillages;
        let t = match m {
            Maillage::Forme(f) => g.formes.get(f as usize),
            Maillage::Porte(_) => self
                .porte
                .and_then(|cle| self.portes.get(&cle))
                .and_then(|p| p.tampon.as_ref()),
            Maillage::Relief => Some(&g.relief),
            Maillage::Peau => Some(&g.peau),
            Maillage::PeauDense(f) => g
                .peaux
                .get(f as usize)
                .and_then(|p| p.as_ref())
                .or_else(|| g.formes.get(f as usize)),
            Maillage::Ferrures => Some(&g.ferrures),
            Maillage::Prisme(f) => g.prisme(f),
            Maillage::Arche { rond } => Some(&g.arches[usize::from(rond)]),
            Maillage::Cristaux => Some(&g.cristaux),
            Maillage::Navette(k) => g.navette.as_ref().and_then(|v| v.get(k)),
        }
        .map(|t| (&*t.sommets, t.nombre));
        // L'emprunt des portes s'arrête ici : le tampon est retenu par Metal.
        let t = t.map(|(s, n)| (s.retain(), n));
        self.lier(t.as_ref().map(|(s, n)| (&**s, *n)));
    }
    fn tracer(&mut self, sommet: &Pose, fragment: &Pose) {
        if self.nombre == 0 {
            return;
        }
        // SAFETY: les poses n'ont que des réels, lus au registre 1 des deux étages.
        unsafe {
            constantes(self.enc, true, 1, sommet);
            constantes(self.enc, false, 1, fragment);
        }
        triangles(self.enc, self.nombre);
    }
}

impl Moteur {
    /// Charge les programmes, l'environnement et les maillages. `ressources`
    /// est le dossier des ressources du jeu (`Maillages`, `Surfaces`,
    /// `Neons.rgba16f`).
    pub fn nouveau(gpu: &Appareil, ressources: &Path, options: Options) -> Resultat<Self> {
        let file = gpu
            .newCommandQueue()
            .ok_or("File de commandes Metal indisponible")?;
        Ok(Self {
            ressources: Ressources::charger(gpu, &file, ressources, &options)?,
            gpu: gpu.retain(),
            file,
            options,
            cibles: Cibles::default(),
            portes: BTreeMap::new(),
            dernier_secteur: -1,
            en_vol: Vec::new(),
        })
    }
    /// Cartes d'une matière de paroi, chargées à la première demande.
    pub fn charger(&mut self, nom: &str) -> Resultat<Cartes> {
        self.ressources
            .surfaces
            .charger(&self.gpu, &self.file, nom)
            .cloned()
    }
    /// Vrai si moins de deux images sont encore en vol : sinon l'hôte saute
    /// l'image entière, simulation comprise. Une commande en échec arrête le
    /// rendu.
    pub fn file_libre(&mut self) -> Resultat<bool> {
        let mut echec = false;
        self.en_vol.retain(|c| {
            let etat = c.status();
            echec |= etat == MTLCommandBufferStatus::Error;
            etat != MTLCommandBufferStatus::Completed && etat != MTLCommandBufferStatus::Error
        });
        if echec {
            return Err("La file de rendu Metal a échoué.".into());
        }
        Ok(self.en_vol.len() < 2)
    }
    /// Prépare la navette dès que la présentation la demande ; vrai si elle
    /// peut être montrée.
    pub fn navette_prete(&mut self, demandee: bool) -> bool {
        self.ressources
            .maillages
            .preparer_navette(&self.gpu, demandee)
    }
    /// Prépare la cible hors écran d'une vue de `largeur` × `hauteur` points,
    /// à deux pixels par point.
    pub fn hors_ecran(&mut self, largeur: f64, hauteur: f64) -> Resultat<()> {
        let taille = ((largeur * 2.) as usize, (hauteur * 2.) as usize);
        let actuelle = self.cibles.hors_ecran.as_ref();
        if actuelle.is_some_and(|[c, _]| (c.width(), c.height()) == taille) {
            return Ok(());
        }
        let creer = |format| {
            texture(&self.gpu, format, taille, false, |d| {
                d.setUsage(MTLTextureUsage::RenderTarget);
                d.setStorageMode(MTLStorageMode::Private);
            })
            .ok_or("Cible hors écran indisponible")
        };
        self.cibles.hors_ecran = Some([
            creer(MTLPixelFormat::BGRA8Unorm_sRGB)?,
            creer(MTLPixelFormat::Depth32Float)?,
        ]);
        Ok(())
    }

    fn cibles_hdr(&mut self, (w, h): (usize, usize)) -> Resultat<()> {
        let c = &mut self.cibles;
        if c.scene
            .as_ref()
            .is_some_and(|t| (t.width(), t.height()) == (w, h))
        {
            return Ok(());
        }
        let hdr = MTLPixelFormat::RGBA16Float;
        let absent = "Surfaces HDR indisponibles";
        c.scene = texture(&self.gpu, hdr, (w, h), false, |d| {
            d.setStorageMode(MTLStorageMode::Private);
            d.setUsage(MTLTextureUsage::RenderTarget | MTLTextureUsage::ShaderRead);
        });
        c.halo = texture(
            &self.gpu,
            hdr,
            ((w / 4).max(1), (h / 4).max(1)),
            false,
            |d| {
                d.setStorageMode(MTLStorageMode::Private);
                d.setUsage(MTLTextureUsage::ShaderWrite | MTLTextureUsage::ShaderRead);
            },
        );
        if c.scene.is_none() || c.halo.is_none() {
            return Err(absent.into());
        }
        let n = self.ressources.programmes.echantillons;
        if n > 1 {
            let multi = |format| {
                texture(&self.gpu, format, (w, h), false, |d| {
                    d.setTextureType(MTLTextureType::Type2DMultisample);
                    // SAFETY: nombre d'échantillons accepté par le GPU au chargement.
                    unsafe { d.setSampleCount(n) };
                    d.setStorageMode(MTLStorageMode::Private);
                    d.setUsage(MTLTextureUsage::RenderTarget);
                })
            };
            c.multi = multi(hdr);
            c.multi_z = multi(MTLPixelFormat::Depth32Float);
            if c.multi.is_none() || c.multi_z.is_none() {
                return Err("Anticrénelage HDR indisponible".into());
            }
        }
        Ok(())
    }
    fn cibles_reflet(&mut self, (rw, rh): (usize, usize)) -> Resultat<()> {
        let c = &mut self.cibles;
        if c.reflet
            .as_ref()
            .is_some_and(|t| (t.width(), t.height()) == (rw, rh))
        {
            return Ok(());
        }
        c.reflet = texture(
            &self.gpu,
            MTLPixelFormat::RGBA16Float,
            (rw, rh),
            true,
            |d| {
                d.setStorageMode(MTLStorageMode::Private);
                d.setUsage(MTLTextureUsage::RenderTarget | MTLTextureUsage::ShaderRead);
            },
        );
        c.reflet_z = texture(
            &self.gpu,
            MTLPixelFormat::Depth32Float,
            (rw, rh),
            false,
            |d| {
                d.setStorageMode(MTLStorageMode::Private);
                d.setUsage(MTLTextureUsage::RenderTarget);
            },
        );
        if c.reflet.is_none() || c.reflet_z.is_none() {
            return Err("Surfaces de reflet indisponibles".into());
        }
        Ok(())
    }

    /// Passe du tunnel : constantes et textures communes, puis les tracés.
    #[expect(clippy::too_many_arguments, reason = "Une passe et ses entrées")]
    fn tunnel(
        &mut self,
        cmd: &Commandes,
        d: &MTLRenderPassDescriptor,
        p: &Preparation,
        jeu: &Jeu,
        confort: bool,
        cartes: [&Cartes; 2],
        (w, h): (usize, usize),
        miroir: bool,
    ) -> Resultat<()> {
        let enc = cmd
            .renderCommandEncoderWithDescriptor(d)
            .ok_or("Passe HDR indisponible")?;
        let _fin = Fin(&enc);
        let c = &self.cibles;
        let reflet = match (&c.reflet, p.reflets && !miroir) {
            (Some(t), true) => t,
            _ => &self.ressources.lumiere,
        };
        if miroir {
            let (rw, rh) = ((w / 2).max(1), (h / 2).max(1));
            if rh >= 8 {
                let limite = rh / 2 - 3;
                enc.setScissorRect(MTLScissorRect {
                    x: 0,
                    y: limite,
                    width: rw,
                    height: rh - limite,
                });
            }
        }
        let scene = jeu.scene;
        let [plan_sommet, plan] = p.plans(jeu, miroir, w, h);
        // SAFETY: registres du sommet « tunnel » et du fragment « surface » ;
        // toutes ces valeurs ne contiennent que des réels, sans bourrage.
        unsafe {
            constantes(&enc, true, 2, &scene.vue);
            constantes(&enc, true, 3, &plan_sommet);
            let fronts = if self.options.relief {
                [scene.reflet.onde, scene.reflet.onde_bis]
            } else {
                [V4::default(); 2]
            };
            constantes(&enc, true, 4, &fronts);
            constantes(&enc, true, 5, &scene.reflet.rythme);
            constantes(&enc, true, 9, &scene.reflet.pulsation);
            constantes(&enc, true, 8, &p.volume);
            constantes(&enc, false, 8, &p.volume);
            constantes(&enc, false, 2, &scene.vue);
            constantes(&enc, false, 3, &scene.reflet);
            constantes(&enc, false, 4, &[p.lumiere.position, p.lumiere.teinte]);
            constantes(&enc, false, 5, &plan);
            constantes(&enc, false, 6, &scene.contacts_sol);
            constantes(&enc, false, 7, &p.illusion);
            constantes(&enc, false, 9, &p.matrice);
        }
        let lumiere = &self.ressources.lumiere;
        textures(&enc, 3, &[&cartes[0][0], &cartes[1][0], lumiere, reflet]);
        let r = &self.ressources;
        let mut passe = PasseMetal {
            enc: &enc,
            gpu: &self.gpu,
            programmes: &r.programmes,
            profondeurs: &r.profondeurs,
            maillages: &r.maillages,
            portes: &mut self.portes,
            cartes,
            miroir,
            porte: None,
            nombre: 0,
            erreur: None,
        };
        passes::tunnel(
            p,
            jeu,
            confort,
            &self.options,
            r.programmes.matieres.is_some(),
            miroir,
            &mut passe,
        );
        passe.erreur.map_or(Ok(()), Err)
    }

    /// Passes du vol : miroir du sol, scène HDR et halo.
    fn vol(
        &mut self,
        cmd: &Commandes,
        pass: &MTLRenderPassDescriptor,
        jeu: &Jeu,
        confort: bool,
        taille: (usize, usize),
    ) -> Resultat<()> {
        self.cibles_hdr(taille)?;
        if self.dernier_secteur != jeu.vol.secteur {
            self.portes.clear();
            self.dernier_secteur = jeu.vol.secteur;
        }
        let p = Preparation::calculer(jeu, confort, &self.options);
        let cartes0 = self.charger(jeu.scene.textures[0])?;
        let cartes1 = self.charger(jeu.scene.textures[1])?;
        let cartes = [&cartes0, &cartes1];
        if p.reflets {
            self.cibles_reflet(((taille.0 / 2).max(1), (taille.1 / 2).max(1)))?;
        }
        let absent = "Surfaces HDR indisponibles";
        if p.reflets {
            let reflet = self.cibles.reflet.clone().ok_or(absent)?;
            let d = cible_simple(&reflet);
            let c = couleur(&d);
            c.setLoadAction(MTLLoadAction::Clear);
            c.setClearColor(MTLClearColor {
                red: 0.013,
                green: 0.018,
                blue: 0.032,
                alpha: 1.,
            });
            let z = d.depthAttachment();
            z.setTexture(self.cibles.reflet_z.as_deref());
            z.setLoadAction(MTLLoadAction::Clear);
            z.setStoreAction(MTLStoreAction::DontCare);
            z.setClearDepth(1.);
            self.tunnel(cmd, &d, &p, jeu, confort, cartes, taille, true)?;
            let enc = cmd.blitCommandEncoder().ok_or("Filtrage du reflet")?;
            enc.generateMipmapsForTexture(&reflet);
            enc.endEncoding();
        }
        let scene = self.cibles.scene.clone().ok_or(absent)?;
        let d = dupliquer(pass);
        let c = couleur(&d);
        if self.ressources.programmes.echantillons > 1 {
            c.setTexture(self.cibles.multi.as_deref());
            c.setResolveTexture(Some(&scene));
            c.setStoreAction(MTLStoreAction::MultisampleResolve);
            let z = d.depthAttachment();
            z.setTexture(self.cibles.multi_z.as_deref());
            z.setStoreAction(MTLStoreAction::DontCare);
        } else {
            c.setTexture(Some(&scene));
            c.setStoreAction(MTLStoreAction::Store);
        }
        self.tunnel(cmd, &d, &p, jeu, confort, cartes, taille, false)?;
        let halo = self.cibles.halo.as_deref().ok_or(absent)?;
        let enc = cmd.computeCommandEncoder().ok_or("Halo HDR")?;
        enc.setComputePipelineState(&self.ressources.programmes.halo);
        // SAFETY: les deux textures HDR vivent jusqu'à la fin des commandes.
        unsafe {
            enc.setTexture_atIndex(Some(&scene), 0);
            enc.setTexture_atIndex(Some(halo), 1);
        }
        enc.dispatchThreads_threadsPerThreadgroup(
            MTLSize {
                width: halo.width(),
                height: halo.height(),
                depth: 1,
            },
            MTLSize {
                width: 8,
                height: 8,
                depth: 1,
            },
        );
        enc.endEncoding();
        Ok(())
    }

    /// Dans la cible : étalonnage de la scène, verre du dialogue et tableau.
    fn composer(
        &mut self,
        cmd: &Commandes,
        pass: &MTLRenderPassDescriptor,
        image: &Image,
        tableau: Option<&mut dyn Tableau>,
        taille: (usize, usize),
    ) -> Resultat<()> {
        let enc = cmd
            .renderCommandEncoderWithDescriptor(pass)
            .ok_or("Composition finale")?;
        let _fin = Fin(&enc);
        let (g, c) = (&self.ressources.programmes, &self.cibles);
        let sans = Some(&*self.ressources.profondeurs.sans);
        let absent = "Surfaces HDR indisponibles";
        if let Some(jeu) = &image.jeu {
            let r = reglage(jeu, image.confort, &self.options);
            enc.setDepthStencilState(sans);
            enc.setRenderPipelineState(&g.etalonnage);
            // SAFETY: registres du programme d'étalonnage, quinze vecteurs de réels.
            unsafe {
                constantes(&enc, true, 0, &PLEIN_ECRAN);
                constantes(&enc, false, 1, &r);
            }
            let scene = c.scene.as_deref().ok_or(absent)?;
            textures(&enc, 0, &[scene, c.halo.as_deref().ok_or(absent)?]);
            triangles(&enc, 6);
        }
        if self.options.tableau
            && image.panneau
            && let Some(jeu) = &image.jeu
        {
            let (cadre, mesures) =
                panneau(image.largeur, image.hauteur, taille, exposition(&jeu.vol));
            enc.setRenderPipelineState(&g.verre);
            enc.setDepthStencilState(sans);
            // SAFETY: registres du programme du verre, deux fois quatre réels.
            unsafe {
                constantes(&enc, true, 0, &cadre);
                constantes(&enc, false, 0, &cadre);
                constantes(&enc, false, 1, &mesures);
            }
            textures(&enc, 0, &[c.scene.as_deref().ok_or(absent)?]);
            triangles(&enc, 6);
        }
        if self.options.tableau
            && let Some(tableau) = tableau
        {
            let (w, h) = taille_tableau(image.largeur, image.hauteur);
            let texture = tableau.peindre(&self.gpu, w, h)?;
            enc.setRenderPipelineState(&g.tableau);
            enc.setDepthStencilState(sans);
            // SAFETY: rectangle de quatre réels au registre 0 du sommet.
            unsafe { constantes(&enc, true, 0, &PLEIN_ECRAN) };
            textures(&enc, 0, &[&texture]);
            triangles(&enc, 6);
        }
        Ok(())
    }

    /// Rend une image dans la cible. Avec `capturer`, attend la fin des
    /// commandes et rend les pixels de la cible.
    pub fn rendre(
        &mut self,
        image: &Image,
        tableau: Option<&mut dyn Tableau>,
        cible: &Cible,
        capturer: bool,
    ) -> Resultat<Option<Capture>> {
        // Comme le client : les objets temporaires de Metal sont rendus à
        // chaque image, quelle que soit la boucle de l'hôte.
        autoreleasepool(|_| self.encoder(image, tableau, cible, capturer))
    }
    fn encoder(
        &mut self,
        image: &Image,
        tableau: Option<&mut dyn Tableau>,
        cible: &Cible,
        capturer: bool,
    ) -> Resultat<Option<Capture>> {
        if image.largeur < 1. || image.hauteur < 1. {
            return Ok(None);
        }
        let hors_ecran = self.cibles.hors_ecran.clone();
        let (sortie, profondeur): (&Texture, &Texture) = match (cible, &hors_ecran) {
            (
                Cible::Ecran {
                    couleur,
                    profondeur,
                    ..
                },
                _,
            ) => (couleur, profondeur),
            (Cible::HorsEcran, Some([c, z])) => (c, z),
            (Cible::HorsEcran, None) => return Err("Cible hors écran non préparée".into()),
        };
        let taille = (sortie.width(), sortie.height());
        let pass = cible_simple(sortie);
        let c = couleur(&pass);
        c.setLoadAction(MTLLoadAction::Clear);
        c.setClearColor(MTLClearColor {
            red: 0.002,
            green: 0.003,
            blue: 0.008,
            alpha: 1.,
        });
        let z = pass.depthAttachment();
        z.setTexture(Some(profondeur));
        z.setClearDepth(1.);
        z.setLoadAction(MTLLoadAction::Clear);
        z.setStoreAction(MTLStoreAction::DontCare);

        let cmd = self
            .file
            .commandBuffer()
            .ok_or("Commandes Metal indisponibles")?;
        if let Some(jeu) = &image.jeu {
            self.vol(&cmd, &pass, jeu, image.confort, taille)?;
        }
        self.composer(&cmd, &pass, image, tableau, taille)?;

        let pas = (taille.0 * 4 + 255) & !255;
        let mut pixels = None;
        if capturer {
            let memoire = self
                .gpu
                .newBufferWithLength_options(pas * taille.1, MTLResourceOptions::StorageModeShared)
                .ok_or("Tampon de capture indisponible")?;
            let enc = cmd.blitCommandEncoder().ok_or("Copie de la capture")?;
            // SAFETY: le tampon reçoit `hauteur` lignes de `pas` octets, sa taille exacte.
            unsafe {
                enc.copyFromTexture_sourceSlice_sourceLevel_sourceOrigin_sourceSize_toBuffer_destinationOffset_destinationBytesPerRow_destinationBytesPerImage(
                    sortie,
                    0,
                    0,
                    MTLOrigin { x: 0, y: 0, z: 0 },
                    MTLSize {
                        width: taille.0,
                        height: taille.1,
                        depth: 1,
                    },
                    &memoire,
                    0,
                    pas,
                    pas * taille.1,
                );
            }
            enc.endEncoding();
            pixels = Some(memoire);
        }
        if let Cible::Ecran { image, .. } = cible {
            cmd.presentDrawable(image);
        }
        cmd.commit();
        // Seule une lecture des pixels par le processeur bloque le rendu.
        if matches!(cible, Cible::HorsEcran) || pixels.is_some() || self.options.synchrone {
            cmd.waitUntilCompleted();
        }
        self.en_vol.push(cmd.clone());
        if matches!(cible, Cible::HorsEcran) && cmd.status() != MTLCommandBufferStatus::Completed {
            return Err("Échec du rendu hors écran".into());
        }
        let Some(memoire) = pixels else {
            return Ok(None);
        };
        if cmd.status() != MTLCommandBufferStatus::Completed {
            return Err("La file de rendu Metal a échoué.".into());
        }
        // SAFETY: les commandes sont terminées ; le tampon partagé contient
        // `pas * hauteur` octets écrits par le GPU.
        let octets = unsafe {
            std::slice::from_raw_parts(memoire.contents().cast::<u8>().as_ptr(), pas * taille.1)
        }
        .to_vec();
        Ok(Some(Capture {
            largeur: taille.0,
            hauteur: taille.1,
            pas,
            octets,
        }))
    }
}
