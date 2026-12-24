//! Vue extérieure de la démonstration : navette, caméra libre et sondes
//! d'atelier. Un seul essai de préparation : un échec reste acquis, comme dans
//! l'original.
use super::*;

impl<D: Direct3d + Clone> Moteur<D> {
    pub fn triangles_vaisseau_demo(&self) -> u32 {
        self.triangles_navette
    }
    pub fn nez_vaisseau_demo(&self) -> f32 {
        self.avant_navette
    }
    /// Un seul essai : un échec reste acquis.
    fn preparer_navette(&mut self) -> bool {
        if self.navette_essaye {
            return self.navette[navette::Matiere::Verriere as usize]
                .buffer
                .is_some();
        }
        self.navette_essaye = true;
        let lots = navette::maillage();
        let mut total = 0;
        for lot in &lots {
            if lot.is_empty() || lot.len() % 3 != 0 {
                return false;
            }
            total += lot.len() / 3;
            for v in lot {
                self.avant_navette = max_std(self.avant_navette, v.p.0[2]);
            }
        }
        if !(1550..=navette::BUDGET_TRIANGLES).contains(&total) {
            return false;
        }
        let mut resultat: [Maillage<D>; navette::NOMBRE] = Default::default();
        for (maille, lot) in resultat.iter_mut().zip(&lots) {
            match self.charger_sommets(lot) {
                Ok(m) => *maille = m,
                Err(_) => return false,
            }
        }
        self.navette = resultat;
        self.triangles_navette = total as u32;
        true
    }
    /// Un seul essai : un échec reste acquis.
    fn initialiser_camera_demo(&mut self) -> bool {
        if self.camera_demo_essaye {
            return self.vertex_demo.is_some()
                && self.pixel_demo.is_some()
                && self.constante_demo.is_some();
        }
        self.camera_demo_essaye = true;
        self.programmes_demo().is_ok()
    }
    fn programmes_demo(&mut self) -> Resultat<()> {
        let d3d = self.d3d.clone();
        let code = self.compiler("tunnelDemo", "vs_5_0", &OPTION_DEMO)?;
        self.vertex_demo = None;
        self.vertex_demo = Some(verifier(
            d3d.create_vertex_shader(self.gpu()?, &code),
            "Sommet caméra Démo QA",
        )?);
        let surface = self.compiler("surfaceDemo", "ps_5_0", &OPTION_DEMO)?;
        self.pixel_demo = None;
        self.pixel_demo = Some(verifier(
            d3d.create_pixel_shader(self.gpu()?, &surface),
            "Matière navette Démo",
        )?);
        let b = DescTampon {
            octets: size_of::<windemo::Base>() as u32,
            usage: D3D11_USAGE_DEFAULT,
            liaisons: D3D11_BIND_CONSTANT_BUFFER,
        };
        self.constante_demo = None;
        self.constante_demo = Some(verifier(
            d3d.create_buffer(self.gpu()?, &b, None),
            "Base caméra Démo QA",
        )?);
        Ok(())
    }
    /// Charge la navette et les programmes de la vue extérieure, avant la
    /// première coupe.
    pub fn preparer_exterieur_demo(&mut self) -> bool {
        self.preparer_navette() && self.initialiser_camera_demo()
    }
    /// Plan extérieur de la démonstration, navette à la profondeur `z`. Faux :
    /// rien n'est dessiné et l'appelant garde la vue du cockpit. Comme sous
    /// Metal, un plan extérieur n'a ni miroir ni optique axiale.
    pub fn rendre_exterieur_demo(
        &mut self,
        plan: &Scene,
        p: &realisation::Plan,
        z: f32,
        cockpit: bool,
        presenter: bool,
    ) -> Resultat<bool> {
        let (projection, monde) = (plan.vue.projection.0, plan.vue.monde.0);
        if !p.exterieur()
            || !z.is_finite()
            || plan.vue.ambiance.0[3] > 0.5
            || !realisation::format(projection[0].into(), projection[1].into())
            || !realisation::navette_cadree(p, z.into(), projection[0] / projection[1], monde[1])
            || !self.preparer_exterieur_demo()
            || z + self.avant_navette + 30. >= monde[2]
        {
            return Ok(false);
        }
        let oeil = windemo::Point {
            x: p.oeil.x,
            y: p.oeil.y,
            z: p.oeil.z,
        };
        let demi = windemo::Point {
            x: monde[0],
            y: monde[1],
            z: 0.,
        };
        let orientation = windemo::orienter(
            oeil, p.lacet, p.tangage, p.focale, demi, true, true, false, true,
        );
        if !windemo::active(&orientation.base) {
            return Ok(false);
        }
        let image = Image {
            miroir: false,
            cockpit,
            presenter,
            ..Default::default()
        };
        let exterieur = Exterieur {
            camera: Some(&orientation),
            navette_z: Some(z),
        };
        self.rendre_vue(plan, &image, exterieur)?;
        Ok(true)
    }
    /// Sonde d'atelier : la scène vue par `plan`, sans miroir ni tableau de
    /// bord. Faux : l'appelant reprend son rendu du cockpit.
    pub fn rendre_camera_demo(&mut self, scene: &Scene, plan: &windemo::Plan) -> Resultat<bool> {
        if !windemo::active(&plan.base)
            || scene.vue.ambiance.0[3] > 0.5
            || !self.initialiser_camera_demo()
        {
            return Ok(false);
        }
        let image = Image {
            miroir: false,
            presenter: false,
            ..Default::default()
        };
        self.rendre_vue(
            scene,
            &image,
            Exterieur {
                camera: Some(plan),
                navette_z: None,
            },
        )?;
        Ok(true)
    }
    pub(super) fn dessiner_navette(&self, k: usize, z: f32) -> Resultat<()> {
        let m = &navette::MATERIAUX[k];
        let p = Pose {
            centre: V4([0., 0., z, 21.]),
            taille: V4([1., 1., 1., 0.]),
            teinte: V4(m.couleur),
            matiere: V4([m.rugosite, m.metal, m.emission, k as f32]),
            ..Default::default()
        };
        self.emettre_pose(&self.navette[k], &p)
    }
}
