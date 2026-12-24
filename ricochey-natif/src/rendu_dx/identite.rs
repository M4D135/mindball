//! Identité de l'adaptateur qui a vraiment rendu l'image (`identifierDXGI` de
//! `windows/RenduVirages.hpp`). Le premier adaptateur énuméré et le type
//! demandé ne suffisent pas.
use super::d3d::*;

pub struct IdentiteDxgi<D: Direct3d> {
    pub adaptateur: D::Adaptateur1,
    /// Ligne du journal d'essai.
    pub ligne: String,
    /// Adaptateur logiciel ou distant alors que le matériel était demandé.
    pub refus: bool,
}
/// Pilote d'affichage de base de Microsoft compris.
pub const fn refuse_materiel(flags: u32, vendeur: u32, modele: u32) -> bool {
    flags & (DXGI_ADAPTER_FLAG_SOFTWARE | DXGI_ADAPTER_FLAG_REMOTE) != 0
        || (vendeur == 0x1414 && modele == 0x008c)
}
/// `renduvirages::ok` : l'opération et le code en décimal.
fn ok<T>(r: Result<T, Hresult>, operation: &str) -> Resultat<T> {
    r.map_err(|hr| Erreur::Execution(format!("{operation} HRESULT={hr}")))
}

pub fn identifier_dxgi<D: Direct3d>(
    d3d: &D,
    gpu: &D::Gpu,
    demande_materiel: bool,
) -> Resultat<IdentiteDxgi<D>> {
    let dxgi = ok(d3d.dxgi(gpu, InterfaceDxgi::Base), "IDXGIDevice")?;
    let base = ok(d3d.get_adapter(&dxgi), "GetAdapter")?;
    let adaptateur = ok(d3d.adaptateur1(&base), "IDXGIAdapter1")?;
    let desc = ok(d3d.get_desc1(&adaptateur), "GetDesc1")?;
    // Jusqu'au zéro final ; un nom vide est refusé comme dans l'original.
    let fin = desc
        .description
        .iter()
        .position(|&c| c == 0)
        .unwrap_or(desc.description.len());
    let nom = String::from_utf16_lossy(&desc.description[..fin]);
    if nom.is_empty() {
        return execution("Nom DXGI");
    }
    let refus = demande_materiel && refuse_materiel(desc.flags, desc.vendeur, desc.modele);
    let ligne = format!(
        "DXGI vendeur={:04X} modele={:04X} flags={:X} luid={:08X}:{:08X} niveau={:04X} refus={} nom={nom}",
        desc.vendeur,
        desc.modele,
        desc.flags,
        desc.luid_haut as u32,
        desc.luid_bas,
        d3d.get_feature_level(gpu),
        u32::from(refus),
    );
    // La ligne de l'original tient dans 768 octets, zéro final compris.
    if ligne.len() >= 768 {
        return execution("Ligne DXGI incomplete");
    }
    Ok(IdentiteDxgi {
        adaptateur,
        ligne,
        refus,
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn adaptateurs_refuses() {
        assert!(refuse_materiel(DXGI_ADAPTER_FLAG_SOFTWARE, 0, 0));
        assert!(refuse_materiel(DXGI_ADAPTER_FLAG_REMOTE, 0, 0));
        assert!(refuse_materiel(0, 0x1414, 0x008c));
        assert!(!refuse_materiel(0, 0x10de, 1));
    }
}
