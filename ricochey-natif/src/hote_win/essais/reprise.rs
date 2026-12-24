//! `--essai-reprise` : les sauvegardes V1 et V2, sans fenêtre.
use super::super::application::{lancer_voyage, partie_classique};
use super::super::systeme::Systeme;
use super::{Dossier, Echec, Journal, OCTETS_REPRISE, REPRISE, octets};
use ricochey::depot::win32::{
    FileReprise, LectureVoyage, RepriseLocale, ReprisesVoyage, destination_ferro2,
};
use ricochey::modes::Mode;
use ricochey::reprise::SECTIONS;
use std::fs;
use std::path::Path;

pub fn essai<S: Systeme>(s: &S, journal: &Path) -> Result<i32, Echec> {
    let dossier = Dossier::creer(s, "Ricochey-reprise-test-", "Dossier d'essai non isolé")?;
    let fichier = dossier.0.join("Voyage-Prisme.sauve");
    let mut out = Journal::ouvrir(journal, "Journal de reprise inaccessible")?;
    let disque = s.disque();
    let ouvrir =
        |fichier: &Path, bareme| RepriseLocale::new(disque.clone(), fichier.into(), bareme);
    let lancer =
        |jeu: &mut _, reprise: Option<_>, neuf| lancer_voyage(jeu, reprise.as_ref(), neuf, (0, 0));
    let depot = ouvrir(&fichier, 1);
    out.exiger(
        depot.lire().statut == LectureVoyage::Absent,
        "Aucun fichier avant un premier Voyage",
    )?;
    {
        let mut file = FileReprise::ouvrir(ouvrir(&fichier, 1))?;
        out.exiger(
            file.proposer(REPRISE),
            "Checkpoint enfile par le meme service que la fenetre",
        )?;
        file.fermer();
        out.exiger(
            !file.avertissement(),
            "File asynchrone drainee a la fermeture",
        )?;
    }
    let fixture = OCTETS_REPRISE.as_bytes();
    out.exiger(
        octets(&fichier) == fixture,
        "Octets identiques au format Mac RICOCHEY-PRISME/1",
    )?;
    let mut jeu = partie_classique();
    let relue = depot.lire();
    out.exiger(
        relue.point == Some(REPRISE)
            && lancer(&mut jeu, relue.point, false)
            && jeu.sauvegarde_voyage() == REPRISE,
        "Sas 106, 43210 points, 3 vies, cap Ambre, bouclier et temps relus dans Partie",
    )?;
    out.exiger(
        jeu.etat().travel == 0. && !jeu.victoire(),
        "Reprise au debut du sas, sans etat de collision improvise",
    )?;
    out.exiger(
        jeu.demarrer(Mode::INFINI, 0, 1) && octets(&fichier) == fixture,
        "Infini ne modifie pas le checkpoint Voyage",
    )?;
    out.exiger(
        lancer(&mut jeu, relue.point, true)
            && jeu.etat().stage == 0
            && jeu.etat().score == 0
            && octets(&fichier) == fixture,
        "Un nouveau Voyage opt-in separe le depart et l'ecriture",
    )?;
    let mut suivant = REPRISE;
    suivant.section = 106;
    suivant.score = 43500;
    out.exiger(
        depot.sauver(&suivant, Some(&REPRISE)) && depot.lire().point == Some(suivant),
        "Remplacement atomique du sas",
    )?;
    out.exiger(
        !depot.sauver(&REPRISE, Some(&REPRISE)) && depot.lire().point == Some(suivant),
        "Ecriture concurrente obsolete refusee",
    )?;
    let mut fin = suivant;
    fin.section = SECTIONS;
    out.exiger(
        depot.sauver(&fin, Some(&suivant))
            && lancer(&mut jeu, depot.lire().point, false)
            && jeu.etat().stage == 0,
        "Voyage termine relu, pas de reprise hors parcours",
    )?;
    let fichier_ferro = destination_ferro2(&fichier);
    let depot_ferro = ouvrir(&fichier_ferro, 2);
    let mut ferro = REPRISE;
    ferro.bareme = 2;
    ferro.score = 812;
    let octets_fin = octets(&fichier);
    {
        let mut files = ReprisesVoyage::ouvrir(&disque, &fichier)?;
        out.exiger(
            files.initial().point == Some(fin),
            "L'ancien profil est encore trouvé quand FERRO 2 est absent",
        )?;
        out.exiger(
            lancer(&mut jeu, files.initial().point, true) && jeu.ferro() && files.proposer(ferro),
            "Le nouveau Voyage opte pour FERRO 2 et écrit dans sa propre file",
        )?;
        files.fermer();
    }
    out.exiger(
        depot_ferro.lire().point == Some(ferro)
            && octets(&fichier) == octets_fin
            && !depot.sauver(&ferro, Some(&fin))
            && !depot_ferro.sauver(&fin, Some(&ferro)),
        "Coexistence des deux formats, aucune écriture transversale",
    )?;
    {
        let files = ReprisesVoyage::ouvrir(&disque, &fichier)?;
        out.exiger(
            files.initial().point == Some(ferro)
                && lancer(&mut jeu, files.initial().point, false)
                && jeu.sauvegarde_voyage() == ferro,
            "FERRO 2 préféré et reprise avec 812 points sur sa propre échelle",
        )?;
    }
    // Un en-tête V1 dans le fichier V2.
    let _ = fs::write(&fichier_ferro, fixture);
    {
        let mut files = ReprisesVoyage::ouvrir(&disque, &fichier)?;
        let ok = files.initial().point.is_none() && files.avertissement() && !files.proposer(ferro);
        files.fermer();
        out.exiger(
            ok && octets(&fichier) == octets_fin && octets(&fichier_ferro) == fixture,
            "FERRO 2 incohérent signalé, les deux fichiers conservés octet pour octet",
        )?;
    }
    let corrompu = b"RICOCHEY-PRISME/1\n105,1,43210,0,8712,1\n";
    let _ = fs::write(&fichier, corrompu);
    out.exiger(
        depot.lire().statut == LectureVoyage::Illisible
            && !depot.sauver(&suivant, None)
            && octets(&fichier) == corrompu,
        "Checkpoint illisible preserve octet pour octet",
    )?;
    Ok(0)
}
