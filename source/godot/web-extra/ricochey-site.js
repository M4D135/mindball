(() => {
	if (window.__ricocheySiteShell) return;
	window.__ricocheySiteShell = true;

	function focusGame() {
		const canvas = document.querySelector("canvas");
		if (canvas) {
			canvas.setAttribute("tabindex", "0");
			canvas.focus({ preventScroll: true });
		}
	}

	function enterGame(site) {
		site.classList.add("is-hidden");
		focusGame();
		window.setTimeout(() => {
			if (site.parentNode) site.parentNode.removeChild(site);
			focusGame();
		}, 260);
	}

	function boot() {
		if (!document.body || document.getElementById("ricochey-site")) return;
		document.documentElement.classList.add("ricochey-site");
		const site = document.createElement("main");
		site.id = "ricochey-site";
		site.className = "rc-site";
		site.setAttribute("aria-label", "Site Ricochey");
		site.innerHTML = `
			<nav class="rc-nav" aria-label="Navigation Ricochey">
				<a class="rc-brand" href="#top">RICOCHEY</a>
				<div class="rc-nav__links">
					<a href="#modes">Modes</a>
					<a href="#controls">Contrôles</a>
					<a href="#downloads">Téléchargements</a>
					<a href="support.html">Support</a>
					<a class="rc-nav__play" href="#play">Jouer</a>
				</div>
			</nav>
			<section class="rc-hero" id="top">
				<div class="rc-hero__content">
					<p class="rc-kicker">Arcade néon 80s / mobile / desktop / web</p>
					<h1 class="rc-title">RICOCHEY</h1>
					<p class="rc-lead">Une bille chrome, une raquette carrée et un tunnel qui se transforme. Joue les cinq premiers stages de la maquette et le même défi quotidien que tous les joueurs.</p>
					<div class="rc-actions" id="play">
						<button class="rc-btn rc-btn--primary" type="button" data-ricochey-play>Jouer maintenant</button>
						<a class="rc-btn rc-btn--ghost" href="#downloads">Télécharger</a>
					</div>
				</div>
			</section>
			<section class="rc-section" id="modes">
				<div class="rc-wrap">
					<p class="rc-kicker">Choisis ton run</p>
					<h2>Quatre campagnes, un défi quotidien.</h2>
					<p>Official pour les niveaux faits main, IA 50 pour la campagne générée, Infini pour la session arcade, Mes Levels pour créer — plus cinq stages UTC identiques pour tous chaque jour.</p>
					<div class="rc-grid">
						<article class="rc-panel">
							<h3>Official</h3>
							<p>Le pack fait main, pret pour les niveaux definitifs.</p>
						</article>
						<article class="rc-panel">
							<h3>IA 50</h3>
							<p>50 niveaux générés et audités, avec obstacles, portes, formes et couleurs.</p>
						</article>
						<article class="rc-panel">
							<h3>Infini</h3>
							<p>Le tunnel continue, le score monte, la démo sait y jouer longtemps.</p>
						</article>
						<article class="rc-panel">
							<h3>Mes levels</h3>
							<p>Éditeur, test immédiat, export JSON hors ligne.</p>
						</article>
					</div>
				</div>
			</section>
			<section class="rc-section rc-section--band" id="controls">
				<div class="rc-wrap rc-split">
					<div>
						<p class="rc-kicker">Contrôle précis</p>
						<h2>Un doigt suffit.</h2>
						<p>Le mode Simple fait avancer automatiquement la bille. Tu gardes toute la précision de la raquette sans tenir deux ou trois doigts sur l’écran.</p>
						<div class="rc-steps">
							<div class="rc-step"><strong>3 défis</strong><span>lancer, viser puis booster dans un tutoriel jouable</span></div>
							<div class="rc-step"><strong>Glisser</strong><span>diriger la raquette avec un doigt</span></div>
							<div class="rc-step"><strong>Boost</strong><span>bouton tactile ou double tap</span></div>
							<div class="rc-step"><strong>Pause</strong><span>arrêter et reprendre immédiatement</span></div>
							<div class="rc-step"><strong>Confort</strong><span>réduire flashs, stroboscope et secousses</span></div>
							<div class="rc-step"><strong>Lisibilité</strong><span>palette daltonienne et HUD agrandi à 124 %</span></div>
							<div class="rc-step"><strong>Reprise</strong><span>le dernier stage validé survit à la fermeture ou au crash</span></div>
							<div class="rc-step"><strong>Médailles</strong><span>temps, précision et ricochets, avec meilleur score local</span></div>
							<div class="rc-step"><strong>Défi du jour</strong><span>cinq stages déterministes, série locale et classement Game Center iOS</span></div>
							<div class="rc-step"><strong>Carte</strong><span>13 chapitres reliés, progression et médailles visibles par stage</span></div>
							<div class="rc-step"><strong>Récupération</strong><span>les stages validés rendent des vies, sans achat ni énergie</span></div>
							<div class="rc-step"><strong>Feedback</strong><span>son et vibrations se coupent séparément et restent mémorisés</span></div>
							<div class="rc-step"><strong>Classique</strong><span>gestes 2/3 doigts toujours disponibles</span></div>
							<div class="rc-step"><strong>PC / Mac</strong><span>Q avance, S boost, D change WIDE/PORTRAIT, 5 lance le défi</span></div>
						</div>
					</div>
					<div class="rc-frame" aria-hidden="true"></div>
				</div>
			</section>
			<section class="rc-section">
				<div class="rc-wrap rc-split">
					<div class="rc-frame" aria-hidden="true"></div>
					<div>
						<p class="rc-kicker">Atelier joueur</p>
						<h2>Créer, tester, partager hors ligne.</h2>
						<p>L’éditeur de niveaux reste intégré au jeu : place murs, obstacles, formes, profondeurs et couleurs, puis lance un test immédiat avant de copier ou d’exporter le JSON. Aucun envoi serveur.</p>
						<div class="rc-actions" style="margin-top:24px">
							<button class="rc-btn" type="button" data-ricochey-play>Ouvrir le jeu</button>
						</div>
					</div>
				</div>
			</section>
			<section class="rc-section rc-section--band" id="downloads">
				<div class="rc-wrap">
					<p class="rc-kicker">Versions</p>
					<h2>Une base, cinq plateformes.</h2>
					<p>La version web sert de démo et de terrain de playtest. Les builds natifs existent déjà ; StoreKit 2 et Game Center sont reliés sur iOS. Signatures boutique, configuration App Store Connect et validation sur appareils réels restent à finaliser.</p>
					<div class="rc-downloads" style="margin-top:26px">
						<a class="rc-download" href="downloads/ricochey-macos.zip">Mac</a>
						<a class="rc-download" href="downloads/ricochey-windows-x86_64.zip">Windows</a>
						<a class="rc-download" href="downloads/ricochey-linux-x86_64.zip">Linux</a>
						<span class="rc-soon" aria-disabled="true">iOS bientôt</span>
						<span class="rc-soon" aria-disabled="true">Versions finales en préparation</span>
					</div>
					<div class="rc-actions" style="margin-top:28px">
						<button class="rc-btn rc-btn--primary" type="button" data-ricochey-play>Lancer la version web</button>
					</div>
				</div>
			</section>
			<footer class="rc-footer">
				<div class="rc-wrap">Ricochey build web · <a href="support.html">Support</a> · <a href="privacy.html">Confidentialité / Privacy</a></div>
			</footer>
		`;
		document.body.appendChild(site);
		for (const play of site.querySelectorAll("[data-ricochey-play]")) {
			play.addEventListener("click", () => enterGame(site), { passive: true });
		}
		site.addEventListener("keydown", (event) => {
			if ((event.key === "Enter" || event.key === " ") && event.target && event.target.matches("[data-ricochey-play]")) {
				event.preventDefault();
				enterGame(site);
			}
		});
	}

	if (document.readyState === "loading") {
		document.addEventListener("DOMContentLoaded", boot, { once: true });
	} else {
		boot();
	}
})();
