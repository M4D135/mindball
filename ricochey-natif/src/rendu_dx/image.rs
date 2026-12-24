//! Une image : le miroir du sol, la scène, le halo, l'étalonnage et le tableau
//! de bord (`Moteur::rendre` de `windows/Direct3D.hpp`).
use super::*;

/// Ce qu'une image garde d'un objet à l'autre.
struct Trace<'a, D: Direct3d> {
    plan: &'a Scene,
    image: &'a Image<'a>,
    ext: Exterieur<'a>,
    /// Cartes des deux secteurs, et secteur dont elles sont en place.
    cartes: [Cartes<D>; 2],
    secteur_charge: i32,
}
fn vision(r: &Refraction) -> Vec<V4> {
    [r.profil, r.signature]
        .into_iter()
        .chain(r.billes)
        .chain(r.cadres)
        .chain(r.sas)
        .collect()
}
fn octets_volume(v: &TranseVolume) -> Vec<u8> {
    let mut o = octets_v4(&[v.dose]);
    o.extend(octets(&v.sas));
    o.extend(octets_v4(&[v.reglages, v.glyphes]));
    o
}
fn octets_reflet(r: &ricochey::scene::Reflet) -> Vec<u8> {
    let v: Vec<V4> = r
        .tint
        .into_iter()
        .chain(r.mat)
        .chain(r.neon)
        .chain([
            r.sections,
            r.raquette,
            r.glow,
            r.atmosphere,
            r.arcade,
            r.chroma,
            r.optique,
        ])
        .chain([r.onde, r.onde_bis, r.rythme])
        .collect();
    octets_v4(&v)
}
fn octets_contacts(c: &ricochey::scene::ContactsSol) -> Vec<u8> {
    let v: Vec<V4> = c
        .empreintes
        .into_iter()
        .chain(c.parametres)
        .chain([c.compteur, c.appuis, c.poids_appuis])
        .collect();
    octets_v4(&v)
}
fn octets_pose(p: &Pose) -> Vec<u8> {
    let [[a, b], [c, d]] = p.ouvertures;
    octets_v4(&[
        p.centre, p.taille, p.angles, p.teinte, p.matiere, a, b, c, d,
    ])
}
fn octets_camera(c: &Camera) -> Vec<u8> {
    octets_v4(&[c.projection, c.monde, c.ambiance, c.neon, c.oeil])
}
fn octets_geometrie(p: &PoseGeometrie) -> Vec<u8> {
    octets_v4(&[p.centre, p.taille, p.commande])
}

impl<D: Direct3d + Clone> Moteur<D> {
    /// Dessine l'image `plan`. Sans effet avant le premier
    /// [`Moteur::dimensionner`] réussi.
    pub fn rendre(&mut self, plan: &Scene, image: &Image<'_>) -> Resultat<()> {
        self.rendre_vue(plan, image, Exterieur::default())
    }
    pub(super) fn rendre_vue(
        &mut self,
        plan: &Scene,
        image: &Image<'_>,
        ext: Exterieur<'_>,
    ) -> Resultat<()> {
        if self.cible.is_none() {
            return Ok(());
        }
        self.arches_visible = 0;
        self.veines_visibles = 0;
        self.traits_oeil_visibles = 0;
        let d3d = self.d3d.clone();
        let d = &d3d;
        {
            let c = self.commandes()?;
            d.ps_set_shader_resources(c, 3, &[None; 3]);
            d.rs_set_state(c, self.raster.as_ref());
            d.ia_set_input_layout(c, self.disposition.as_ref());
            d.ia_set_primitive_topology(c, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            d.vs_set_shader(c, self.vertex.as_ref());
            d.ps_set_shader(c, self.pixel.as_ref());
            let cb: [Option<&D::Tampon>; 7] = std::array::from_fn(|i| self.constantes[i].as_ref());
            d.vs_set_constant_buffers(c, 0, &cb);
            d.ps_set_constant_buffers(c, 0, &cb);
            d.ps_set_constant_buffers(c, 7, &[self.constantes[7].as_ref()]);
            self.constante(7, &octets_v4(&vision(&image.vision)))?;
            self.constante(6, &octets_volume(&image.volume))?;
            if let Some(camera) = ext.camera {
                let mut vue = plan.vue;
                vue.oeil = V4([camera.oeil.x, camera.oeil.y, camera.oeil.z, 0.]);
                if camera.focale > 0. {
                    vue.projection.0[2] = camera.focale;
                }
                let base = [camera.base.droite, camera.base.verticale, camera.base.avant];
                if let Some(tampon) = &self.constante_demo {
                    d.update_buffer(c, tampon, &octets_v4(&base));
                }
                d.vs_set_constant_buffers(c, 8, &[self.constante_demo.as_ref()]);
                d.vs_set_shader(c, self.vertex_demo.as_ref());
                d.ps_set_shader(c, self.pixel_demo.as_ref());
                self.constante(1, &octets_camera(&vue))?;
            } else {
                self.constante(1, &octets_camera(&plan.vue))?;
            }
            self.constante(2, &octets_reflet(&plan.reflet))?;
            self.constante(4, &octets_contacts(&plan.contacts_sol))?;
        }
        let cartes0 = self.charger_surface(plan.textures[0])?;
        let cartes1 = if plan.reflet.sections.0[1] > 0.5 {
            self.charger_surface(plan.textures[1])?
        } else {
            cartes0.clone()
        };
        let c = self.commandes()?;
        d.ps_set_samplers(
            c,
            0,
            &[
                self.repete.as_ref(),
                self.equirect.as_ref(),
                self.bord.as_ref(),
            ],
        );
        d.ps_set_shader_resources(c, 2, &[self.environnement.as_ref()]);
        let mut trace = Trace {
            plan,
            image,
            ext,
            cartes: [cartes0, cartes1],
            secteur_charge: -1,
        };
        if image.miroir {
            self.passe(&mut trace, true)?;
            let c = self.commandes()?;
            d.generate_mips(c, self.reflet_hdr.source.as_ref());
            d.ps_set_shader_resources(c, 3, &[self.reflet_hdr.source.as_ref()]);
        }
        self.passe(&mut trace, false)?;
        let c = self.commandes()?;
        d.ia_set_input_layout(c, None);
        d.vs_set_shader(c, self.plein_ecran.as_ref());
        d.om_set_blend_state(c, self.melanges[0].as_ref(), u32::MAX);
        d.om_set_depth_stencil_state(c, None, 0);
        d.om_set_render_targets(c, &[self.halo_hdr.couleur.as_ref()], None);
        self.cadre(self.halo_hdr.w, self.halo_hdr.h)?;
        d.ps_set_shader_resources(c, 4, &[self.scene_hdr.source.as_ref()]);
        d.ps_set_shader(c, self.halo_pixel.as_ref());
        d.draw(c, 3, 0);
        d.om_set_render_targets(c, &[self.cible.as_ref()], None);
        self.cadre(self.largeur, self.hauteur)?;
        d.ps_set_shader_resources(c, 5, &[self.halo_hdr.source.as_ref()]);
        d.ps_set_shader(c, self.etalonnage_pixel.as_ref());
        d.draw(c, 3, 0);
        d.ps_set_shader_resources(c, 3, &[None; 3]);
        if image.cockpit && self.cockpit_vue.is_some() {
            d.ps_set_shader_resources(c, 6, &[self.cockpit_vue.as_ref()]);
            d.ps_set_shader(c, self.cockpit_pixel.as_ref());
            d.draw(c, 3, 0);
            d.ps_set_shader_resources(c, 6, &[None]);
        }
        if let (Some(chaine), true) = (&self.chaine, image.presenter) {
            verifier(d.present(chaine, 1, 0), "Présentation DXGI")?;
        }
        Ok(())
    }
    fn constante(&self, rang: usize, donnees: &[u8]) -> Resultat<()> {
        if let Some(tampon) = &self.constantes[rang] {
            self.d3d.update_buffer(self.commandes()?, tampon, donnees);
        }
        Ok(())
    }
    fn cadre(&self, w: u32, h: u32) -> Resultat<()> {
        let v = Cadre {
            largeur: w as f32,
            hauteur: h as f32,
            loin: 1.,
            ..Default::default()
        };
        self.d3d.rs_set_viewports(self.commandes()?, &[v]);
        Ok(())
    }
    fn etats(&self, profondeur: usize, melange: usize) -> Resultat<()> {
        let c = self.commandes()?;
        self.d3d
            .om_set_depth_stencil_state(c, self.profondeur_etats[profondeur].as_ref(), 0);
        self.d3d
            .om_set_blend_state(c, self.melanges[melange].as_ref(), u32::MAX);
        Ok(())
    }
    /// Pose, géométrie, tampon de sommets et dessin d'un maillage.
    fn emettre(&self, m: &Maillage<D>, pose: &PoseGeometrie) -> Resultat<()> {
        self.constante(3, &octets_geometrie(pose))?;
        let c = self.commandes()?;
        self.d3d
            .ia_set_vertex_buffers(c, m.buffer.as_ref(), m.pas, 0);
        self.d3d.draw(c, m.sommets, 0);
        Ok(())
    }
    /// Un maillage hors de la liste des objets, posé tel quel.
    pub(super) fn emettre_pose(&self, m: &Maillage<D>, p: &Pose) -> Resultat<()> {
        self.constante(0, &octets_pose(p))?;
        self.emettre(
            m,
            &PoseGeometrie {
                centre: p.centre,
                taille: p.taille,
                ..Default::default()
            },
        )
    }
    /// Un objet de la scène : sa porte est maillée au besoin, une paroi est
    /// découpée là où une onde ou la vision d'une capsule la déforment.
    fn dessin(&mut self, t: &mut Trace<'_, D>, o: &Dessin) -> Resultat<()> {
        let Trace { plan, image, .. } = *t;
        let Ok(forme) = usize::try_from(o.forme.rang(Plateforme::Windows)) else {
            return Ok(());
        };
        let cle = if o.porte >= 0 {
            let Some(porte) = plan.portes.get(o.porte as usize) else {
                return Ok(());
            };
            if !self
                .portes_actives
                .get(&porte.cle)
                .is_some_and(|p| p.identique(porte))
            {
                let trous: Vec<_> = porte.trous.iter().map(|h| h.percage()).collect();
                let sommets =
                    maillage::maillage(porte.largeur, porte.hauteur, porte.epaisseur, &trous);
                let sommets: Vec<f32> = sommets
                    .iter()
                    .flat_map(|s| [s.p, s.n, s.t])
                    .flatten()
                    .collect();
                self.portes_actives
                    .entry(porte.cle)
                    .or_insert_with(|| Porte {
                        maille: Maillage::default(),
                        description: None,
                    });
                let maille =
                    self.charger(&octets(&sommets), size_of::<maillage::Sommet>() as u32)?;
                if let Some(p) = self.portes_actives.get_mut(&porte.cle) {
                    p.maille = maille;
                    p.description = Some(porte.clone());
                }
            }
            Some(porte.cle)
        } else {
            None
        };
        let g = match cle {
            Some(cle) => match self.portes_actives.get(&cle) {
                Some(p) => &p.maille,
                None => return Ok(()),
            },
            None => &self.formes[forme],
        };
        if g.sommets == 0 {
            return Ok(());
        }
        if t.secteur_charge != o.secteur {
            t.secteur_charge = o.secteur;
            let cartes = &t.cartes[usize::from(o.secteur != 0)];
            let maps = [cartes[0].as_ref(), cartes[1].as_ref()];
            self.d3d
                .ps_set_shader_resources(self.commandes()?, 0, &maps);
        }
        self.constante(0, &octets_pose(&o.pose))?;
        let (centre, taille, monde) = (o.pose.centre, o.pose.taille, plan.vue.monde);
        let ([cx, cy, cz, cw], [tx, ty, tz, _]) = (centre.0, taille.0);
        let paroi = o.forme == Forme::Bloc && entier(cw) <= Surface::Sol as i32;
        if image.volume.dose.0[0] > 0.001 && paroi && tz > 180. {
            let face = if tx <= 5. && (cx.abs() - monde.0[0]).abs() < 8. {
                if cx < 0. { -1 } else { 1 }
            } else if ty <= 5. && (cy.abs() - monde.0[1]).abs() < 8. {
                if cy < 0. { -2 } else { 2 }
            } else {
                0
            };
            if face != 0 {
                let commande = V4([face as f32, 0., 0., 0.]);
                return self.emettre(
                    &self.peau_capsule,
                    &PoseGeometrie {
                        centre,
                        taille,
                        commande,
                    },
                );
            }
        }
        if image.relief && paroi {
            let mut face = 0;
            let mut zone = relief::Intervalle::default();
            for onde in [plan.reflet.onde, plan.reflet.onde_bis] {
                let f = relief::face(centre, taille, monde, onde);
                if f == 0 {
                    continue;
                }
                let z = relief::zone(centre, taille, f, onde);
                if face != 0 {
                    zone.debut = min_std(zone.debut, z.debut);
                    zone.fin = max_std(zone.fin, z.fin);
                } else {
                    zone = z;
                    face = f;
                }
            }
            if face != 0 && zone.fin - zone.debut > 0.01 {
                let tranche = |a: f32, b: f32, courbe: bool| -> Resultat<()> {
                    if b - a <= 0.01 {
                        return Ok(());
                    }
                    let commande = V4([if courbe { face as f32 } else { 0. }, 0., 0., 0.]);
                    let mut p = PoseGeometrie {
                        centre,
                        taille,
                        commande,
                    };
                    p.centre.0[2] = (a + b) * 0.5;
                    p.taille.0[2] = b - a;
                    self.emettre(if courbe { &self.grille_onde } else { g }, &p)
                };
                let demi = tz * 0.5;
                tranche(cz - demi, zone.debut, false)?;
                tranche(zone.debut, zone.fin, true)?;
                return tranche(zone.fin, cz + demi, false);
            }
        }
        self.emettre(
            g,
            &PoseGeometrie {
                centre,
                taille,
                ..Default::default()
            },
        )
    }
    /// Une passe : le miroir du sol, ou la scène.
    fn passe(&mut self, t: &mut Trace<'_, D>, miroir: bool) -> Resultat<()> {
        let Trace {
            plan, image, ext, ..
        } = *t;
        let d3d = self.d3d.clone();
        let (largeur, hauteur) = (self.largeur as f32, self.hauteur as f32);
        let monde = plan.vue.monde.0;
        let volume = &image.volume;
        let [dose, _, motif, sas] = volume.dose.0;
        {
            let c = self.commandes()?;
            let hdr = if miroir {
                &self.reflet_hdr
            } else {
                &self.scene_hdr
            };
            let z = if miroir {
                self.reflet_hdr.profondeur.as_ref()
            } else {
                self.profondeur.as_ref()
            };
            d3d.om_set_render_targets(c, &[hdr.couleur.as_ref()], z);
            self.cadre(hdr.w, hdr.h)?;
            let fond = if miroir {
                [0.013, 0.018, 0.032, 1.]
            } else {
                [0.002, 0.003, 0.008, 1.]
            };
            d3d.clear_render_target_view(c, hdr.couleur.as_ref(), fond);
            d3d.clear_depth_stencil_view(c, z, D3D11_CLEAR_DEPTH, 1., 0);
            let reflet = image.miroir && !miroir;
            let reglages = Passe {
                miroir: V4([
                    if miroir { 1. } else { 0. },
                    monde[1] - 3.5,
                    if reflet { largeur } else { 0. },
                    if reflet { hauteur } else { 0. },
                ]),
                composition: V4([0., 0., largeur, hauteur]),
                impact: self.impact,
                eclat: self.eclat,
            };
            let passe = [
                reglages.miroir,
                reglages.composition,
                reglages.impact,
                reglages.eclat,
            ];
            self.constante(5, &octets_v4(&passe))?;
        }
        self.etats(0, 0)?;
        let mut fondus: Vec<&Dessin> = Vec::new();
        for o in &plan.objets {
            let mat = entier(o.pose.centre.0[3]);
            let sol = mat == Surface::Sol as i32 || mat == Surface::Cadre as i32;
            if mat == Surface::Verre as i32 || mat == Surface::Fissure as i32 || (miroir && sol) {
                continue;
            }
            if o.pose.teinte.0[3] < 1. {
                fondus.push(o);
                continue;
            }
            self.dessin(t, o)?;
        }
        if let (false, Some(z)) = (miroir, ext.navette_z) {
            for k in 0..navette::Matiere::Verriere as usize {
                self.dessiner_navette(k, z)?;
            }
        }
        // Une seule pièce près de l'œil, hors du miroir et hors de la scène
        // physique.
        if !miroir && image.ferrures {
            let mut p = cockpit::montage(&plan.vue, plan.vue.ambiance.0[3] > 0.5);
            p.matiere.0[3] = if image.eclairage_cockpit { 1. } else { 0. };
            self.emettre_pose(&self.ferrures_cockpit, &p)?;
        }
        if !miroir && dose > 0.001 && (8. ..16.).contains(&motif) {
            self.etats(2, 2)?;
            for o in plan.objets.iter().filter(|o| o.porte >= 0) {
                let Some(porte) = plan.portes.get(o.porte as usize) else {
                    continue;
                };
                let p = transe::montage(&o.pose, &porte.trous, &plan.vue, dose);
                if p.teinte.0[3] <= 0.001 {
                    continue;
                }
                let rond = porte.trous.first().is_some_and(|h| h.forme == "round");
                self.emettre_pose(&self.arches_conte[usize::from(rond)], &p)?;
                self.arches_visible += 1;
            }
        }
        if !miroir && !image.oeil.is_empty() {
            self.etats(2, 2)?;
            for p in image.oeil {
                self.dessin(
                    t,
                    &Dessin {
                        pose: *p,
                        forme: Forme::Bloc,
                        secteur: 0,
                        porte: -1,
                    },
                )?;
                self.traits_oeil_visibles += 1;
            }
        }
        tri::trier(&mut fondus, |a, b| a.pose.centre.0[2] > b.pose.centre.0[2]);
        for o in fondus {
            // Prépasse de profondeur : une seule surface transparente par pixel.
            self.etats(0, 1)?;
            self.dessin(t, o)?;
            self.etats(1, 2)?;
            self.dessin(t, o)?;
        }
        if !miroir {
            self.etats(2, 2)?;
            if dose > 0.001 && (32. ..40.).contains(&motif) {
                let oeil = plan.vue.oeil.0[2];
                let distance = 720f32;
                let repere = ((oeil + 350.) / distance).floor() * distance;
                for i in 0..prisme::LIMITE / 2 {
                    let z = repere + (i + 1) as f32 * distance;
                    let proche = |s: &&f32| (z - **s).abs() < 205.;
                    if volume
                        .sas
                        .iter()
                        .take(usize::try_from(entier(sas)).unwrap_or(0))
                        .any(|s| proche(&s))
                    {
                        continue;
                    }
                    for cote in [-1f32, 1.] {
                        let x = cote * monde[0];
                        let paroi = plan.objets.iter().any(|o| {
                            let ([cx, _, cz, cw], [tx, _, tz, _]) =
                                (o.pose.centre.0, o.pose.taille.0);
                            entier(cw) == Surface::Paroi as i32
                                && tx <= 5.
                                && (cx - x).abs() < 8.
                                && (cz - z).abs() < tz * 0.5
                        });
                        if !paroi {
                            continue;
                        }
                        let h = 0.24 + 0.19 * (z * 0.008 + cote).sin();
                        let p = prisme::montage(z, cote, h, &plan.vue, dose);
                        if p.teinte.0[3] <= 0.001 {
                            continue;
                        }
                        self.emettre_pose(&self.veines_fractales, &p)?;
                        self.veines_visibles += 1;
                    }
                }
            }
            for o in &plan.objets {
                let mat = entier(o.pose.centre.0[3]);
                if mat == Surface::Verre as i32 || mat == Surface::Fissure as i32 {
                    self.dessin(t, o)?;
                }
                // Dans la boucle, comme l'original : la verrière est dessinée
                // une fois par objet de la scène.
                if let Some(z) = ext.navette_z {
                    self.dessiner_navette(navette::Matiere::Verriere as usize, z)?;
                }
            }
        }
        d3d.om_set_render_targets(self.commandes()?, &[], None);
        Ok(())
    }
}
