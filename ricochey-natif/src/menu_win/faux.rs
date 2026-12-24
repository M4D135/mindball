//! Faux GDI des bancs et des tests, jumeau de `controles/faux-gdi` : rien
//! n'est dessiné, chaque appel est écrit dans un flux avec ses arguments et ce
//! qu'il rend. Les mêmes objets, la même fausse police et les mêmes pannes des
//! deux côtés, pour que les flux se comparent octet par octet.
use super::gdi::{EnteteImage, Gdi, Poignee, Point, PointF, Police, Rect, Taille, large};
use std::cell::RefCell;
use std::ffi::c_void;
use std::io::Write;
use std::path::Path;
use std::rc::Rc;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Genre {
    Libre,
    Contexte,
    Image,
    Brosse,
    Stylo,
    Police,
    Region,
    Graphique,
    Degrade,
    Chemin,
    Photo,
    Session,
}
#[derive(Clone, Copy)]
struct Objet {
    genre: Genre,
    hauteur: i32,
    graisse: i32,
}
/// Objets choisis dans un contexte, par leur numéro. Les objets d'origine de
/// Windows ont des numéros négatifs, -1 - i pour `GetStockObject(i)` : ils ne
/// croisent jamais ceux des objets créés, qui montent.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Selection {
    pub image: i32,
    pub brosse: i32,
    pub stylo: i32,
    pub police: i32,
}
impl Default for Selection {
    fn default() -> Self {
        Self {
            image: -100,
            brosse: -1,
            stylo: -8,
            police: -14,
        }
    }
}
/// Ce que décide le scénario : métrique de la fausse police et pannes.
#[derive(Clone, Copy, Debug)]
pub struct Reglages {
    pub etroitesse: i32,
    pub interligne: i32,
    /// Un appel sur n échoue.
    pub panne_mesure: i32,
    pub panne_contexte: bool,
    pub panne_image: bool,
    pub panne_graphique: bool,
    /// Incohérence qu'un vrai GDI ne montre pas.
    pub image_sans_pixels: bool,
    pub statut_session: i32,
    pub statut_photo: i32,
    pub largeur_photo: u32,
    pub hauteur_photo: u32,
}
impl Default for Reglages {
    fn default() -> Self {
        Self {
            etroitesse: 560,
            interligne: 133,
            panne_mesure: 0,
            panne_contexte: false,
            panne_image: false,
            panne_graphique: false,
            image_sans_pixels: false,
            statut_session: 0,
            statut_photo: 0,
            largeur_photo: 0,
            hauteur_photo: 0,
        }
    }
}

pub struct Monde {
    objets: Vec<Objet>,
    selections: Vec<Selection>,
    piles: Vec<Vec<Selection>>,
    vivants: i32,
    mesures: i32,
    pub reglages: Reglages,
    sortie: Box<dyn Write>,
    /// Points rendus pour toute image : assez pour les plus grandes du jeu.
    pixels: Vec<u8>,
}
impl Monde {
    pub fn octets(&mut self, o: &[u8]) {
        self.sortie.write_all(o).expect("écriture du flux");
    }
    pub fn e(&mut self, x: i32) {
        self.octets(&x.to_le_bytes());
    }
    pub fn code(&mut self, x: u8) {
        self.octets(&[x]);
    }
    pub fn reel(&mut self, x: f32) {
        self.octets(&x.to_bits().to_le_bytes());
    }
    pub fn lettres(&mut self, t: &[u16]) {
        self.e(t.len() as i32);
        let o: Vec<u8> = t.iter().flat_map(|c| c.to_le_bytes()).collect();
        self.octets(&o);
    }
    fn creer(&mut self, genre: Genre, hauteur: i32, graisse: i32) -> i32 {
        self.objets.push(Objet {
            genre,
            hauteur,
            graisse,
        });
        self.selections.push(Selection::default());
        self.piles.push(Vec::new());
        self.vivants += 1;
        self.objets.len() as i32 - 1
    }
    fn genre(&self, i: i32) -> Genre {
        // Objets d'origine : brosses 0 à 5, stylos 6 à 8, polices 10 à 17.
        match i {
            -6..=-1 => Genre::Brosse,
            -9..=-7 => Genre::Stylo,
            -18..=-11 => Genre::Police,
            -100 => Genre::Image,
            _ if i > 0 => self
                .objets
                .get(i as usize)
                .map_or(Genre::Libre, |o| o.genre),
            _ => Genre::Libre,
        }
    }
    fn liberer(&mut self, i: i32, genre: Genre) {
        if self.genre(i) == genre && i > 0 {
            self.objets[i as usize].genre = Genre::Libre;
            self.vivants -= 1;
        }
    }
    fn selection(&self, dc: i32) -> Selection {
        let choisie = usize::try_from(dc)
            .ok()
            .and_then(|i| self.selections.get(i));
        choisie.copied().unwrap_or_default()
    }
    fn points(&mut self, p: &[Point]) {
        self.e(p.len() as i32);
        for p in p {
            self.e(p.x);
            self.e(p.y);
        }
    }
    fn dimension(&mut self, op: u8, image: i32, largeur: bool) -> u32 {
        let photo = (self.genre(image) == Genre::Photo).then(|| self.objets[image as usize]);
        let valeur = photo.map_or(0, |o| if largeur { o.graisse } else { o.hauteur });
        self.code(op);
        self.e(image);
        self.e(if photo.is_some() { 0 } else { 2 });
        self.e(valeur);
        valeur as u32
    }
}
/// Largeur d'une lettre de la fausse police, en millièmes de corps.
fn chasse(c: u16) -> i64 {
    if c == 32 {
        260
    } else {
        380 + i64::from(u32::from(c).wrapping_mul(37) % 330)
    }
}
fn id(p: Poignee) -> i32 {
    p.0 as i32
}
fn poignee(i: i32) -> Poignee {
    Poignee(i as isize)
}

/// Une vue sur le monde commun : chaque tracé en reçoit une copie.
#[derive(Clone)]
pub struct Faux(Rc<RefCell<Monde>>);
impl Faux {
    pub fn new(sortie: Box<dyn Write>) -> Self {
        let libre = Objet {
            genre: Genre::Libre,
            hauteur: 0,
            graisse: 0,
        };
        Self(Rc::new(RefCell::new(Monde {
            objets: vec![libre],
            selections: vec![Selection::default()],
            piles: vec![Vec::new()],
            vivants: 0,
            mesures: 0,
            reglages: Reglages::default(),
            sortie,
            pixels: vec![0; 8 << 20],
        })))
    }
    /// Accès au flux et aux réglages, pour le banc.
    pub fn monde<R>(&self, f: impl FnOnce(&mut Monde) -> R) -> R {
        f(&mut self.0.borrow_mut())
    }
    pub fn vivants(&self) -> i32 {
        self.0.borrow().vivants
    }
    /// Objets choisis dans un contexte et nombre d'états sauvegardés.
    pub fn selection(&self, dc: Poignee) -> (Selection, i32) {
        let m = self.0.borrow();
        let pile = usize::try_from(id(dc)).ok().and_then(|i| m.piles.get(i));
        (m.selection(id(dc)), pile.map_or(0, |p| p.len() as i32))
    }
    // Appels de l'application (hote_win), avec les codes de faux-hote/windows.h.
    /// `BeginPaint`, `tracer`, `EndPaint`.
    pub fn peindre(&self, possible: bool, tracer: &mut dyn FnMut(Poignee)) {
        let dc = {
            let mut m = self.0.borrow_mut();
            let r = if possible {
                m.creer(Genre::Contexte, 0, 0)
            } else {
                0
            };
            m.code(60);
            m.e(r);
            r
        };
        tracer(poignee(dc));
        let mut m = self.0.borrow_mut();
        m.code(61);
        m.e(dc);
        m.liberer(dc, Genre::Contexte);
    }
    pub fn image_compatible(&self, dc: Poignee, w: i32, h: i32) -> Poignee {
        let mut m = self.0.borrow_mut();
        let r = if m.reglages.panne_image {
            0
        } else {
            m.creer(Genre::Image, 0, 0)
        };
        m.code(62);
        for x in [id(dc), w, h, r] {
            m.e(x);
        }
        poignee(r)
    }
    pub fn copier_image(&self, vers: Poignee, [w, h]: [i32; 2], de: Poignee) {
        let mut m = self.0.borrow_mut();
        let image = m.selection(id(de)).image;
        m.code(63);
        for x in [id(vers), w, h, id(de), image] {
            m.e(x);
        }
    }
    pub fn lire_point(&self, dc: Poignee, x: i32, y: i32) {
        let mut m = self.0.borrow_mut();
        m.code(64);
        for x in [id(dc), x, y] {
            m.e(x);
        }
    }
    pub fn vider(&self) {
        self.0
            .borrow_mut()
            .sortie
            .flush()
            .expect("écriture du flux");
    }
}
impl Gdi for Faux {
    fn create_compatible_dc(&mut self, dc: Poignee) -> Poignee {
        let mut m = self.0.borrow_mut();
        let r = if m.reglages.panne_contexte {
            0
        } else {
            m.creer(Genre::Contexte, 0, 0)
        };
        m.code(1);
        m.e(id(dc));
        m.e(r);
        poignee(r)
    }
    fn create_dib_section(
        &mut self,
        dc: Poignee,
        entete: &EnteteImage,
        usage: u32,
    ) -> (Poignee, *mut c_void) {
        let mut m = self.0.borrow_mut();
        let possible = !m.reglages.panne_image
            && m.genre(id(dc)) == Genre::Contexte
            && entete.largeur > 0
            && entete.hauteur != 0;
        let r = if possible {
            m.creer(Genre::Image, 0, 0)
        } else {
            0
        };
        m.code(2);
        m.e(id(dc));
        // biSize, puis les champs de l'en-tête dans l'ordre de Windows.
        let champs = [
            40,
            entete.largeur,
            entete.hauteur,
            entete.plans.into(),
            entete.bits.into(),
            entete.compression as i32,
            0,
            0,
            0,
            0,
            0,
            usage as i32,
            0,
            0,
            r,
        ];
        champs.into_iter().for_each(|x| m.e(x));
        let pixels = if possible && !m.reglages.image_sans_pixels {
            m.pixels.as_mut_ptr().cast()
        } else {
            std::ptr::null_mut()
        };
        (poignee(r), pixels)
    }
    fn select_object(&mut self, dc: Poignee, objet: Poignee) -> Poignee {
        let mut m = self.0.borrow_mut();
        let (d, o) = (id(dc), id(objet));
        let mut avant = 0;
        if m.genre(d) == Genre::Contexte {
            let genre = m.genre(o);
            let s = &mut m.selections[d as usize];
            let place = match genre {
                Genre::Image => Some(&mut s.image),
                Genre::Brosse => Some(&mut s.brosse),
                Genre::Stylo => Some(&mut s.stylo),
                Genre::Police => Some(&mut s.police),
                _ => None,
            };
            if let Some(place) = place {
                avant = std::mem::replace(place, o);
            }
        }
        m.code(3);
        m.e(d);
        m.e(o);
        m.e(avant);
        poignee(avant)
    }
    fn delete_object(&mut self, objet: Poignee) -> bool {
        let mut m = self.0.borrow_mut();
        let o = id(objet);
        let g = m.genre(o);
        let gdi = [
            Genre::Image,
            Genre::Brosse,
            Genre::Stylo,
            Genre::Police,
            Genre::Region,
        ];
        let ok = o > 0 && gdi.contains(&g);
        if ok {
            m.liberer(o, g);
        }
        m.code(4);
        m.e(o);
        m.e(ok.into());
        ok
    }
    fn delete_dc(&mut self, dc: Poignee) -> bool {
        let mut m = self.0.borrow_mut();
        let ok = m.genre(id(dc)) == Genre::Contexte;
        m.liberer(id(dc), Genre::Contexte);
        m.code(5);
        m.e(id(dc));
        m.e(ok.into());
        ok
    }
    fn create_solid_brush(&mut self, couleur: u32) -> Poignee {
        let mut m = self.0.borrow_mut();
        let r = m.creer(Genre::Brosse, 0, 0);
        m.code(6);
        m.e(couleur as i32);
        m.e(r);
        poignee(r)
    }
    fn fill_rect(&mut self, dc: Poignee, r: &Rect, brosse: Poignee) {
        let mut m = self.0.borrow_mut();
        m.code(7);
        [id(dc), r.gauche, r.haut, r.droite, r.bas, id(brosse)]
            .into_iter()
            .for_each(|x| m.e(x));
    }
    fn get_stock_object(&mut self, i: i32) -> Poignee {
        let mut m = self.0.borrow_mut();
        m.code(8);
        m.e(i);
        m.e(-1 - i);
        poignee(-1 - i)
    }
    fn polygon(&mut self, dc: Poignee, points: &[Point]) {
        let mut m = self.0.borrow_mut();
        let s = m.selection(id(dc));
        m.code(9);
        m.e(id(dc));
        m.points(points);
        m.e(s.brosse);
        m.e(s.stylo);
    }
    fn create_pen(&mut self, style: i32, largeur: i32, couleur: u32) -> Poignee {
        let mut m = self.0.borrow_mut();
        let r = m.creer(Genre::Stylo, 0, 0);
        m.code(10);
        [style, largeur, couleur as i32, r]
            .into_iter()
            .for_each(|x| m.e(x));
        poignee(r)
    }
    fn polyline(&mut self, dc: Poignee, points: &[Point]) {
        let mut m = self.0.borrow_mut();
        let s = m.selection(id(dc));
        m.code(11);
        m.e(id(dc));
        m.points(points);
        m.e(s.stylo);
    }
    fn create_font(&mut self, p: &Police) -> Poignee {
        let mut m = self.0.borrow_mut();
        let r = m.creer(Genre::Police, p.hauteur.wrapping_abs(), p.graisse);
        m.code(12);
        let champs = [
            p.hauteur,
            p.largeur,
            p.echappement,
            p.orientation,
            p.graisse,
            p.italique as i32,
            p.souligne as i32,
            p.barre as i32,
            p.jeu as i32,
            p.sortie as i32,
            p.decoupe as i32,
            p.qualite as i32,
            p.famille as i32,
        ];
        champs.into_iter().for_each(|x| m.e(x));
        m.lettres(&large(p.nom));
        m.e(r);
        poignee(r)
    }
    fn get_text_extent_point32(&mut self, dc: Poignee, texte: &[u16]) -> Option<Taille> {
        let mut m = self.0.borrow_mut();
        let r = m.reglages;
        let police = m.selection(id(dc)).police;
        let panne = r.panne_mesure > 0 && {
            m.mesures += 1;
            m.mesures % r.panne_mesure == 0
        };
        m.code(13);
        m.e(id(dc));
        m.lettres(texte);
        m.e(police);
        m.e((!panne).into());
        if panne {
            return None;
        }
        let (corps, graisse) = if police < 0 {
            (16, 400)
        } else {
            let o = m.objets[police as usize];
            (o.hauteur, o.graisse)
        };
        let somme: i64 = texte.iter().map(|c| chasse(*c)).sum();
        let gras = if graisse >= 600 { 106 } else { 100 };
        let cx = somme * i64::from(corps) / 1000 * gras / 100 * i64::from(r.etroitesse) / 560;
        let t = Taille {
            cx: cx as i32,
            cy: (i64::from(corps) * i64::from(r.interligne) / 100) as i32,
        };
        m.e(t.cx);
        m.e(t.cy);
        Some(t)
    }
    fn set_text_color(&mut self, dc: Poignee, couleur: u32) {
        let mut m = self.0.borrow_mut();
        m.code(14);
        m.e(id(dc));
        m.e(couleur as i32);
    }
    fn set_bk_mode(&mut self, dc: Poignee, mode: i32) {
        let mut m = self.0.borrow_mut();
        m.code(15);
        m.e(id(dc));
        m.e(mode);
    }
    fn draw_text(&mut self, dc: Poignee, texte: &[u16], r: &Rect, format: u32) {
        let mut m = self.0.borrow_mut();
        let police = m.selection(id(dc)).police;
        m.code(16);
        m.e(id(dc));
        m.e(-1);
        m.lettres(texte);
        [r.gauche, r.haut, r.droite, r.bas, format as i32, police]
            .into_iter()
            .for_each(|x| m.e(x));
    }
    fn gdi_flush(&mut self) {
        self.0.borrow_mut().code(17);
    }
    fn move_to_ex(&mut self, dc: Poignee, x: i32, y: i32) {
        let mut m = self.0.borrow_mut();
        m.code(18);
        [id(dc), x, y, 0].into_iter().for_each(|x| m.e(x));
    }
    fn line_to(&mut self, dc: Poignee, x: i32, y: i32) {
        let mut m = self.0.borrow_mut();
        let stylo = m.selection(id(dc)).stylo;
        m.code(19);
        [id(dc), x, y, stylo].into_iter().for_each(|x| m.e(x));
    }
    fn create_polygon_rgn(&mut self, points: &[Point], mode: i32) -> Poignee {
        let mut m = self.0.borrow_mut();
        let r = m.creer(Genre::Region, 0, 0);
        m.code(20);
        m.points(points);
        m.e(mode);
        m.e(r);
        poignee(r)
    }
    fn save_dc(&mut self, dc: Poignee) -> i32 {
        let mut m = self.0.borrow_mut();
        let s = m.selection(id(dc));
        let d = id(dc) as usize;
        let niveau = match m.piles.get_mut(d) {
            Some(pile) => {
                pile.push(s);
                pile.len() as i32
            }
            None => 0,
        };
        m.code(21);
        m.e(id(dc));
        m.e(niveau);
        niveau
    }
    fn select_clip_rgn(&mut self, dc: Poignee, region: Poignee) {
        let mut m = self.0.borrow_mut();
        m.code(22);
        m.e(id(dc));
        m.e(id(region));
    }
    fn restore_dc(&mut self, dc: Poignee, niveau: i32) -> bool {
        let mut m = self.0.borrow_mut();
        let d = id(dc) as usize;
        let garde = usize::try_from(niveau).ok().and_then(|n| n.checked_sub(1));
        let etat = garde.and_then(|n| m.piles.get(d)?.get(n).copied().map(|s| (n, s)));
        if let Some((n, s)) = etat {
            m.selections[d] = s;
            m.piles[d].truncate(n);
        }
        m.code(23);
        m.e(id(dc));
        m.e(niveau);
        m.e(etat.is_some().into());
        etat.is_some()
    }

    fn gdiplus_startup(&mut self) -> Option<usize> {
        let mut m = self.0.borrow_mut();
        let statut = m.reglages.statut_session;
        let r = if statut == 0 {
            m.creer(Genre::Session, 0, 0)
        } else {
            0
        };
        m.code(30);
        [1, 0, 0, 0, 0, statut, r].into_iter().for_each(|x| m.e(x));
        (statut == 0).then_some(r as usize)
    }
    fn gdiplus_shutdown(&mut self, jeton: usize) {
        let mut m = self.0.borrow_mut();
        m.liberer(jeton as i32, Genre::Session);
        m.code(31);
        m.e(jeton as i32);
    }
    fn gdip_load_image_from_file(&mut self, fichier: &Path) -> (bool, Poignee) {
        let mut m = self.0.borrow_mut();
        let r = m.reglages;
        let image = if r.statut_photo == 0 {
            m.creer(Genre::Photo, r.hauteur_photo as i32, r.largeur_photo as i32)
        } else {
            0
        };
        m.code(32);
        m.lettres(&large(&fichier.to_string_lossy()));
        m.e(r.statut_photo);
        m.e(image);
        (r.statut_photo == 0, poignee(image))
    }
    fn gdip_get_image_width(&mut self, image: Poignee) -> u32 {
        self.0.borrow_mut().dimension(33, id(image), true)
    }
    fn gdip_get_image_height(&mut self, image: Poignee) -> u32 {
        self.0.borrow_mut().dimension(34, id(image), false)
    }
    fn gdip_dispose_image(&mut self, image: Poignee) {
        let mut m = self.0.borrow_mut();
        m.liberer(id(image), Genre::Photo);
        m.code(35);
        m.e(id(image));
    }
    fn gdip_create_from_hdc(&mut self, dc: Poignee) -> Poignee {
        let mut m = self.0.borrow_mut();
        let r = if m.reglages.panne_graphique {
            0
        } else {
            m.creer(Genre::Graphique, 0, 0)
        };
        m.code(36);
        m.e(id(dc));
        m.e(r);
        poignee(r)
    }
    fn gdip_delete_graphics(&mut self, graphique: Poignee) {
        let mut m = self.0.borrow_mut();
        m.liberer(id(graphique), Genre::Graphique);
        m.code(37);
        m.e(id(graphique));
    }
    fn gdip_create_line_brush(
        &mut self,
        a: PointF,
        b: PointF,
        couleurs: (u32, u32),
        mode: i32,
    ) -> Poignee {
        let mut m = self.0.borrow_mut();
        let r = m.creer(Genre::Degrade, 0, 0);
        m.code(38);
        [a.x, a.y, b.x, b.y].into_iter().for_each(|x| m.reel(x));
        [couleurs.0 as i32, couleurs.1 as i32, mode, r]
            .into_iter()
            .for_each(|x| m.e(x));
        poignee(r)
    }
    fn gdip_fill_rectangle_i(&mut self, graphique: Poignee, brosse: Poignee, r: [i32; 4]) {
        let mut m = self.0.borrow_mut();
        m.code(39);
        m.e(id(graphique));
        m.e(id(brosse));
        r.into_iter().for_each(|x| m.e(x));
    }
    fn gdip_delete_brush(&mut self, brosse: Poignee) {
        let mut m = self.0.borrow_mut();
        m.liberer(id(brosse), Genre::Degrade);
        m.code(40);
        m.e(id(brosse));
    }
    fn gdip_set_interpolation_mode(&mut self, graphique: Poignee, mode: i32) {
        let mut m = self.0.borrow_mut();
        m.code(41);
        m.e(id(graphique));
        m.e(mode);
    }
    fn gdip_set_pixel_offset_mode(&mut self, graphique: Poignee, mode: i32) {
        let mut m = self.0.borrow_mut();
        m.code(42);
        m.e(id(graphique));
        m.e(mode);
    }
    fn gdip_create_path(&mut self, mode: i32) -> Poignee {
        let mut m = self.0.borrow_mut();
        let r = m.creer(Genre::Chemin, 0, 0);
        m.code(43);
        m.e(mode);
        m.e(r);
        poignee(r)
    }
    fn gdip_add_path_polygon(&mut self, chemin: Poignee, points: &[PointF]) {
        let mut m = self.0.borrow_mut();
        m.code(44);
        m.e(id(chemin));
        m.e(points.len() as i32);
        for p in points {
            m.reel(p.x);
            m.reel(p.y);
        }
    }
    fn gdip_set_clip_path(&mut self, graphique: Poignee, chemin: Poignee, mode: i32) {
        let mut m = self.0.borrow_mut();
        m.code(45);
        [id(graphique), id(chemin), mode]
            .into_iter()
            .for_each(|x| m.e(x));
    }
    fn gdip_draw_image_rect(&mut self, graphique: Poignee, image: Poignee, r: [f32; 4]) {
        let mut m = self.0.borrow_mut();
        m.code(46);
        m.e(id(graphique));
        m.e(id(image));
        r.into_iter().for_each(|x| m.reel(x));
    }
    fn gdip_delete_path(&mut self, chemin: Poignee) {
        let mut m = self.0.borrow_mut();
        m.liberer(id(chemin), Genre::Chemin);
        m.code(47);
        m.e(id(chemin));
    }
}

#[cfg(test)]
mod tests {
    use super::super::accueil::{Accueil, ImagePont};
    use super::super::cockpit::{AvisSauvegarde, Cockpit, EtatCockpit, TamponIndisponible};
    use super::*;

    fn faux() -> Faux {
        Faux::new(Box::new(std::io::sink()))
    }

    #[test]
    fn le_tableau_de_bord_rend_tout_ce_qu_il_prend() {
        let gdi = faux();
        let mut c = Cockpit::new(gdi.clone());
        let mut e = EtatCockpit {
            voyage: true,
            vies: 3,
            total: 160,
            ..EtatCockpit::default()
        };
        assert_eq!(c.tracer(&e), Ok(true));
        assert_eq!(c.tracer(&e), Ok(false));
        assert_eq!((c.largeur(), c.hauteur()), (956, 440));
        assert!(c.compteur_complet() && !c.octets().is_null());
        // Le contexte et son image, rien d'autre.
        assert_eq!(gdi.vivants(), 2);
        e.portrait = true;
        e.sauvegarde = AvisSauvegarde::Echec;
        assert_eq!(c.tracer(&e), Ok(true));
        assert_eq!((c.largeur(), c.hauteur()), (440, 956));
        assert_eq!(c.aide_affichee(), "Sauvegarde impossible");
        assert_eq!(gdi.vivants(), 2);
        c.invalider();
        assert_eq!(c.tracer(&e), Ok(true));
        drop(c);
        assert_eq!(gdi.vivants(), 0);
    }

    #[test]
    fn avis_juge_sur_ses_trois_lignes() {
        let gdi = faux();
        let mut c = Cockpit::new(gdi.clone());
        let e = EtatCockpit {
            portrait: true,
            vies: 3,
            sauvegarde: AvisSauvegarde::Echec,
            ..EtatCockpit::default()
        };
        assert_eq!(c.tracer(&e), Ok(true));
        assert!(c.aide_complete());
        // Lignes trop hautes pour la première boîte seulement, puis pour les
        // deux premières : l'avis n'est complet que si les trois rentrent.
        for interligne in [170, 175] {
            gdi.monde(|m| m.reglages.interligne = interligne);
            c.invalider();
            assert_eq!(c.tracer(&e), Ok(true));
            assert!(!c.aide_complete());
        }
    }

    #[test]
    fn la_fausse_police_suit_son_corps() {
        let mut gdi = faux();
        let dc = gdi.create_compatible_dc(Poignee::NULLE);
        let mot = large("RICOCHEY");
        let origine = gdi.get_text_extent_point32(dc, &mot);
        // Bien plus d'objets que Windows n'en fournit d'origine : leurs numéros
        // ne doivent jamais se confondre.
        for _ in 0..3000 {
            let brosse = gdi.create_solid_brush(0);
            gdi.delete_object(brosse);
        }
        let mesure = |gdi: &mut Faux, hauteur| {
            let police = gdi.create_font(&Police {
                hauteur,
                largeur: 0,
                echappement: 0,
                orientation: 0,
                graisse: 700,
                italique: 0,
                souligne: 0,
                barre: 0,
                jeu: 1,
                sortie: 0,
                decoupe: 0,
                qualite: 4,
                famille: 32,
                nom: "Segoe UI",
            });
            let avant = gdi.select_object(dc, police);
            let t = gdi.get_text_extent_point32(dc, &mot);
            assert_eq!(gdi.select_object(dc, avant), police);
            assert!(gdi.delete_object(police));
            t.map(|t| (t.cx, t.cy))
        };
        let (petit, grand) = (mesure(&mut gdi, -10), mesure(&mut gdi, -40));
        assert_eq!(petit.map(|t| t.1), Some(13));
        assert_eq!(grand.map(|t| t.1), Some(53));
        assert!(petit.map(|t| t.0 * 3) < grand.map(|t| t.0));
        assert_eq!(gdi.get_text_extent_point32(dc, &mot), origine);
        assert_eq!(gdi.vivants(), 1);
    }

    #[test]
    fn image_refusee() {
        let gdi = faux();
        let mut c = Cockpit::new(gdi.clone());
        gdi.monde(|m| m.reglages.panne_image = true);
        let e = EtatCockpit::default();
        assert_eq!(c.tracer(&e), Err(TamponIndisponible));
        assert!(c.octets().is_null());
        gdi.monde(|m| m.reglages.panne_contexte = true);
        // Le contexte existe déjà : l'original ne recrée rien et trace sans image.
        assert_eq!(c.tracer(&e), Ok(true));
        assert!(c.octets().is_null());
    }

    #[test]
    fn l_accueil_rend_tout_ce_qu_il_prend() {
        let mut gdi = faux();
        let dc = gdi.create_compatible_dc(Poignee::NULLE);
        let avant = gdi.selection(dc);
        let mut pont = ImagePont::new(gdi.clone());
        gdi.monde(|m| (m.reglages.largeur_photo, m.reglages.hauteur_photo) = (1536, 1024));
        pont.ouvrir(Path::new("pont.png"));
        assert!(pont.image().is_some());
        for (w, h) in [(1280, 720), (440, 956), (0, 0)] {
            let a = Accueil {
                w,
                h,
                reprise: true,
                ..Accueil::default()
            };
            a.dessiner(&mut gdi, dc, 12, None);
            a.dessiner(&mut gdi, dc, 12, pont.image());
            assert_eq!(gdi.selection(dc), avant);
            // Le contexte, la session GDI+ et la photo.
            assert_eq!(gdi.vivants(), 3);
        }
        gdi.monde(|m| m.reglages.statut_photo = 3);
        pont.ouvrir(Path::new("absent.png"));
        assert!(pont.image().is_some());
        drop(pont);
        assert_eq!(gdi.vivants(), 1);
    }
}
