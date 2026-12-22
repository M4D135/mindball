//! Passes HDR, miroir, géométrie des parois, composition et interface.
use crate::paroi::{Peau, Pose, tranches};
use ferro_rendu::{
    PLEIN_ECRAN, V4,
    metal::{api::*, *},
};
#[repr(C)]
struct Cible<'a> {
    cmd: Commande<'a>,
    pass: Description<'a>,
    scene: Image<'a>,
    multi: Image<'a>,
    multi_z: Image<'a>,
    reflet: Image<'a>,
    reflet_z: Image<'a>,
    n: usize,
    miroir: bool,
}
#[repr(C)]
struct Entrees<'a> {
    vue: &'a [V4; 5],
    reflet: &'a [V4; 16],
    lumiere: &'a [V4; 2],
    contacts: &'a [V4; 27],
    illusion: &'a V4,
    matrice: &'a V4,
    volume: &'a [V4; 5],
    textures: [Image<'a>; 4],
    sol: f32,
    lacet: f32,
    tangage: f32,
    navette: bool,
    reflets: bool,
}
fn installer(p: &Cible<'_>, u: &Entrees<'_>) -> Option<Brut> {
    let cmd = p.cmd.get()?;
    let scene = p.scene.get()?;
    let d = if p.miroir {
        let d = cible_simple(p.reflet.get()?);
        let c = couleur(&d);
        c.setLoadAction(MTLLoadAction::Clear);
        c.setClearColor(MTLClearColor {
            red: 0.013,
            green: 0.018,
            blue: 0.032,
            alpha: 1.,
        });
        let z = d.depthAttachment();
        z.setTexture(p.reflet_z.get());
        z.setLoadAction(MTLLoadAction::Clear);
        z.setStoreAction(MTLStoreAction::DontCare);
        z.setClearDepth(1.);
        d
    } else {
        let d = dupliquer(p.pass.get()?);
        let c = couleur(&d);
        if p.n > 1 {
            c.setTexture(p.multi.get());
            c.setResolveTexture(Some(scene));
            c.setStoreAction(MTLStoreAction::MultisampleResolve);
            let z = d.depthAttachment();
            z.setTexture(p.multi_z.get());
            z.setStoreAction(MTLStoreAction::DontCare);
        } else {
            c.setTexture(Some(scene));
            c.setStoreAction(MTLStoreAction::Store)
        }
        d
    };
    let enc = cmd.renderCommandEncoderWithDescriptor(&d)?;
    if p.miroir {
        let t = p.reflet.get()?;
        if t.height() >= 8 {
            let y = t.height() / 2 - 3;
            enc.setScissorRect(MTLScissorRect {
                x: 0,
                y,
                width: t.width(),
                height: t.height() - y,
            });
        }
    }
    let direct = u.reflets && !p.miroir;
    let plan = V4([
        f32::from(p.miroir),
        u.sol,
        if direct { scene.width() as f32 } else { 0. },
        if direct { scene.height() as f32 } else { 0. },
    ]);
    let sommet = if u.navette && !p.miroir {
        V4([-1., u.sol, u.lacet, u.tangage])
    } else {
        plan
    };
    // Registres du sommet tunnel et du fragment surface de Jeu.metal.
    unsafe {
        constantes(&enc, true, 2, u.vue);
        constantes(&enc, true, 3, &sommet);
        constantes(&enc, true, 4, &[u.reflet[13], u.reflet[14]]);
        constantes(&enc, true, 5, &u.reflet[15]);
        constantes(&enc, true, 8, u.volume);
        constantes(&enc, false, 8, u.volume);
        constantes(&enc, false, 2, u.vue);
        constantes(&enc, false, 3, u.reflet);
        constantes(&enc, false, 4, u.lumiere);
        constantes(&enc, false, 5, &plan);
        constantes(&enc, false, 6, u.contacts);
        constantes(&enc, false, 7, u.illusion);
        constantes(&enc, false, 9, u.matrice);
        for (i, t) in u.textures.iter().enumerate() {
            enc.setFragmentTexture_atIndex(t.get(), 3 + i)
        }
    }
    Some(transferer(Some(enc)))
}
#[unsafe(no_mangle)]
unsafe extern "C" fn ricochey_passe(p: &Cible<'_>, u: &Entrees<'_>) -> Brut {
    installer(p, u).unwrap_or(std::ptr::null_mut())
}
#[repr(C)]
#[derive(Clone, Copy)]
struct Maillage<'a> {
    buffer: Tampon<'a>,
    nombre: usize,
}
#[repr(C)]
struct Objet<'a> {
    cartes: [Image<'a>; 3],
    maillage: Maillage<'a>,
    relief: Maillage<'a>,
    peau: Maillage<'a>,
    pose: &'a Pose,
    vue: &'a [V4; 5],
    reflet: &'a [V4; 16],
    dose: f32,
    bloc: bool,
    ondule: bool,
}
fn tracer(enc: &Encodeur, m: Maillage<'_>, vertex: &Pose, fragment: &Pose) {
    if m.nombre == 0 {
        return;
    }
    // Le maillage possède le nombre de sommets annoncé et reste en vie pendant le dessin.
    unsafe {
        enc.setVertexBuffer_offset_atIndex(m.buffer.get(), 0, 0);
        constantes(enc, true, 1, vertex);
        constantes(enc, false, 1, fragment);
        enc.drawPrimitives_vertexStart_vertexCount(MTLPrimitiveType::Triangle, 0, m.nombre)
    }
}
#[unsafe(no_mangle)]
unsafe extern "C" fn ricochey_objet(p: Passe<'_>, o: &Objet<'_>) -> bool {
    let Some(enc) = p.get() else { return false };
    for (i, t) in o.cartes.iter().enumerate() {
        unsafe { enc.setFragmentTexture_atIndex(t.get(), i) }
    }
    if o.bloc {
        tranches(
            o.pose,
            o.vue[1],
            [o.reflet[13], o.reflet[14]],
            o.dose,
            o.ondule,
            |pose, peau| {
                let m = match peau {
                    Peau::Objet => o.maillage,
                    Peau::Capsule => o.peau,
                    Peau::Relief => o.relief,
                };
                tracer(enc, m, pose, o.pose);
            },
        );
    } else {
        tracer(enc, o.maillage, o.pose, o.pose)
    }
    true
}
#[unsafe(no_mangle)]
unsafe extern "C" fn ricochey_lot(p: Passe<'_>, m: Maillage<'_>, pose: &Pose) -> bool {
    let Some(enc) = p.get() else { return false };
    tracer(enc, m, pose, pose);
    true
}
#[repr(C)]
struct Final<'a> {
    cmd: Commande<'a>,
    pass: Description<'a>,
    profondeur: Profondeur<'a>,
    etalonnage: Programme<'a>,
    verre: Programme<'a>,
    tableau: Programme<'a>,
    scene: Image<'a>,
    halo: Image<'a>,
    image: Image<'a>,
    reglage: [f32; 60],
    cadre: [f32; 4],
    mesures: [f32; 4],
    jeu: bool,
    panneau: bool,
}
fn composer(p: &Final<'_>) -> Option<()> {
    let enc = Dessin::ouvrir(p.cmd, p.pass.get()?)?;
    enc.setDepthStencilState(p.profondeur.get());
    if p.jeu {
        enc.setRenderPipelineState(p.etalonnage.get()?);
        unsafe {
            constantes(&enc, true, 0, &PLEIN_ECRAN);
            constantes(&enc, false, 1, &p.reglage);
            ecran(&enc, &[p.scene.get()?, p.halo.get()?], 6)
        }
    }
    if p.panneau {
        enc.setRenderPipelineState(p.verre.get()?);
        unsafe {
            constantes(&enc, true, 0, &p.cadre);
            constantes(&enc, false, 0, &p.cadre);
            constantes(&enc, false, 1, &p.mesures);
            ecran(&enc, &[p.scene.get()?], 6)
        }
    }
    if let Some(image) = p.image.get() {
        enc.setRenderPipelineState(p.tableau.get()?);
        unsafe { carte(&enc, image, &PLEIN_ECRAN) }
    }
    Some(())
}
const _: () = {
    assert!(size_of::<Final>() == 352);
    assert!(size_of::<Cible>() == 72);
    assert!(size_of::<Entrees>() == 104);
    assert!(size_of::<Objet>() == 104);
};
#[unsafe(no_mangle)]
unsafe extern "C" fn ricochey_composer(p: &Final<'_>) -> bool {
    composer(p).is_some()
}

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_bibliotheque(
    gpu: Gpu<'_>,
    options: Options<'_>,
    composition: bool,
) -> Compilation {
    let src = if composition {
        ferro_nuanceurs::ricochey_composition::programme::SOURCE
    } else {
        ferro_nuanceurs::ricochey_jeu::programme::SOURCE
    };
    compiler(gpu, src, Some(options))
}

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_bibliotheque_voyage(
    gpu: Gpu<'_>,
    options: Options<'_>,
    composition: bool,
) -> Compilation {
    if composition {
        return ricochey_bibliotheque(gpu, options, true);
    }
    compiler(gpu, ferro_nuanceurs::ricochey_jeu::voyage(), Some(options))
}
