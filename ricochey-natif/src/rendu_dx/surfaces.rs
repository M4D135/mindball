//! Textures de surface (`windows/Surfaces.hpp`) : décodage des PNG par WIC,
//! réduction Fant à 512 points au plus et téléversement avec ses niveaux.
//!
//! Le décodage reste celui de Windows : mêmes appels, donc mêmes pixels.
use super::d3d::*;
use ricochey::nombres::max_std;
use std::path::Path;

/// `AppartementCom` : COM ouvert pour la durée du moteur. Si le fil est déjà
/// dans un autre mode, on s'en sert sans le fermer.
struct AppartementCom<D: Direct3d> {
    d3d: D,
    resultat: Hresult,
}
impl<D: Direct3d> AppartementCom<D> {
    fn ouvrir(d3d: D) -> Resultat<Self> {
        let resultat = d3d.co_initialize_ex(COINIT_MULTITHREADED);
        if resultat != RPC_E_CHANGED_MODE && echoue(resultat) {
            return Err(Erreur::Systeme(resultat, "Initialisation du décodage WIC"));
        }
        Ok(Self { d3d, resultat })
    }
}
impl<D: Direct3d> Drop for AppartementCom<D> {
    fn drop(&mut self) {
        if !echoue(self.resultat) {
            self.d3d.co_uninitialize();
        }
    }
}

/// Pixels RGBA d'une surface.
pub struct Pixels {
    pub w: u32,
    pub h: u32,
    pub data: Vec<u8>,
}
// Le décodeur est libéré avant la fermeture de COM : l'ordre des champs compte.
pub struct Surfaces<D: Direct3d> {
    codec: D::Codec,
    com: AppartementCom<D>,
}
impl<D: Direct3d + Clone> Surfaces<D> {
    pub fn nouveau(d3d: &D) -> Resultat<Self> {
        let com = AppartementCom::ouvrir(d3d.clone())?;
        let codec = verifier(d3d.creer_codec(), "Création du décodeur PNG Windows")?;
        Ok(Self { codec, com })
    }
    /// Image d'un fichier, ramenée à 512 points pour son plus grand côté.
    pub fn lire(&self, fichier: &Path) -> Resultat<Pixels> {
        let d = &self.com.d3d;
        let decodeur = verifier(
            d.create_decoder_from_filename(
                &self.codec,
                fichier,
                GENERIC_READ,
                WIC_DECODE_METADATA_CACHE_ON_DEMAND,
            ),
            "Texture de surface introuvable",
        )?;
        let image = verifier(d.get_frame(&decodeur, 0), "Image PNG absente")?;
        let (mut w, mut h) = verifier(d.get_size(&image), "Dimensions PNG illisibles")?;
        if w == 0 || h == 0 || w > 4096 || h > 4096 {
            return execution("Dimensions PNG hors contrat");
        }
        let echelle;
        let mut source = SourceWic::Image(&image);
        if max_std(w, h) > 512 {
            let m = max_std(w, h);
            w = max_std(1, w * 512 / m);
            h = max_std(1, h * 512 / m);
            echelle = verifier(
                d.create_bitmap_scaler(&self.codec),
                "Redimensionneur de surface",
            )?;
            let mode = WIC_BITMAP_INTERPOLATION_MODE_FANT;
            verifier(
                d.initialiser_echelle(&echelle, &image, w, h, mode),
                "Conversion vers 512 px",
            )?;
            source = SourceWic::Echelle(&echelle);
        }
        let convertisseur = verifier(d.create_format_converter(&self.codec), "Convertisseur RGBA")?;
        verifier(
            d.initialiser_convertisseur(
                &convertisseur,
                source,
                WIC_BITMAP_DITHER_TYPE_NONE,
                WIC_BITMAP_PALETTE_TYPE_CUSTOM,
            ),
            "Conversion RGBA",
        )?;
        let mut data = vec![0; w as usize * h as usize * 4];
        verifier(
            d.copy_pixels(&convertisseur, w * 4, &mut data),
            "Lecture de la surface PNG",
        )?;
        Ok(Pixels { w, h, data })
    }
    /// Texture d'un PNG avec tous ses niveaux, en couleurs (`srgb`) ou en
    /// valeurs brutes pour les normales.
    pub fn png(
        &self,
        gpu: &D::Gpu,
        commandes: &D::Commandes,
        fichier: &Path,
        srgb: bool,
    ) -> Resultat<D::VueSource> {
        let d = &self.com.d3d;
        let Pixels { w, h, data } = self.lire(fichier)?;
        let t = DescTexture {
            largeur: w,
            hauteur: h,
            tranches: 1,
            echantillons: 1,
            usage: D3D11_USAGE_DEFAULT,
            liaisons: D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE,
            format: if srgb {
                DXGI_FORMAT_R8G8B8A8_UNORM_SRGB
            } else {
                DXGI_FORMAT_R8G8B8A8_UNORM
            },
            divers: D3D11_RESOURCE_MISC_GENERATE_MIPS,
            ..Default::default()
        };
        let texture = verifier(d.create_texture_2d(gpu, &t), "Téléversement de la surface")?;
        let vue = verifier(
            d.create_shader_resource_view(gpu, &texture),
            "Vue de la surface Direct3D",
        )?;
        d.update_texture(commandes, &texture, &data, w * 4);
        d.generate_mips(commandes, Some(&vue));
        Ok(vue)
    }
}
