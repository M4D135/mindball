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
					<a href="#controls">Controles</a>
					<a href="#downloads">Downloads</a>
					<a class="rc-nav__play" href="#play">Jouer</a>
				</div>
			</nav>
			<section class="rc-hero" id="top">
				<div class="rc-hero__content">
					<p class="rc-kicker">Arcade neon 80s / mobile / desktop / web</p>
					<h1 class="rc-title">RICOCHEY</h1>
					<p class="rc-lead">Une bille chrome, une raquette carre, des tunnels qui changent entre portrait et wide, et des niveaux IA jouables direct dans le navigateur.</p>
					<div class="rc-actions" id="play">
						<button class="rc-btn rc-btn--primary" type="button" data-ricochey-play>Jouer maintenant</button>
						<a class="rc-btn rc-btn--ghost" href="#downloads">Telecharger</a>
					</div>
				</div>
			</section>
			<section class="rc-section" id="modes">
				<div class="rc-wrap">
					<p class="rc-kicker">Choisis ton run</p>
					<h2>Quatre facons de jouer.</h2>
					<p>Official pour les niveaux faits main, IA 50 pour la campagne generee, Infini pour la session arcade, Mes Levels pour creer et partager.</p>
					<div class="rc-grid">
						<article class="rc-panel">
							<h3>Official</h3>
							<p>Le pack fait main, pret pour les niveaux definitifs.</p>
						</article>
						<article class="rc-panel">
							<h3>IA 50</h3>
							<p>50 niveaux generes et audites, avec obstacles, portes, formes et couleurs.</p>
						</article>
						<article class="rc-panel">
							<h3>Infini</h3>
							<p>Le tunnel continue, le score monte, la demo sait y jouer longtemps.</p>
						</article>
						<article class="rc-panel">
							<h3>Mes levels</h3>
							<p>Editeur, test immediat, partage avec les amis.</p>
						</article>
					</div>
				</div>
			</section>
			<section class="rc-section rc-section--band" id="controls">
				<div class="rc-wrap rc-split">
					<div>
						<p class="rc-kicker">Controle precision</p>
						<h2>Doigts, souris, clavier.</h2>
						<p>Le meme gameplay partout : raquette carre, collision precise, pas de hitbox cachee.</p>
						<div class="rc-steps">
							<div class="rc-step"><strong>1 doigt</strong><span>viser avec la raquette relative</span></div>
							<div class="rc-step"><strong>2 doigts</strong><span>avancer dans le tunnel</span></div>
							<div class="rc-step"><strong>3 doigts</strong><span>boost temporaire</span></div>
							<div class="rc-step"><strong>S / D</strong><span>S avance, D boost. D hors jeu change la vue.</span></div>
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
						<h2>Creer, tester, envoyer.</h2>
						<p>L'editeur de niveaux reste integre au jeu : place murs, obstacles, formes, profondeurs, couleurs, puis lance un test immediat avant partage.</p>
						<div class="rc-actions" style="margin-top:24px">
							<button class="rc-btn" type="button" data-ricochey-play>Ouvrir le jeu</button>
						</div>
					</div>
				</div>
			</section>
			<section class="rc-section rc-section--band" id="downloads">
				<div class="rc-wrap">
					<p class="rc-kicker">Versions</p>
					<h2>Web, Mac, Windows, Linux.</h2>
					<p>La version web est jouable ici. Les builds desktop sont disponibles en telechargement; iOS et Android arriveront plus tard en liens stores.</p>
					<div class="rc-downloads" style="margin-top:26px">
						<a class="rc-download" href="downloads/ricochey-macos.zip">Mac</a>
						<a class="rc-download" href="downloads/ricochey-windows-x86_64.zip">Windows</a>
						<a class="rc-download" href="downloads/ricochey-linux-x86_64.zip">Linux</a>
						<span class="rc-soon" aria-disabled="true">iOS bientot</span>
						<span class="rc-soon" aria-disabled="true">Android bientot</span>
					</div>
					<div class="rc-actions" style="margin-top:28px">
						<button class="rc-btn rc-btn--primary" type="button" data-ricochey-play>Lancer la version web</button>
					</div>
				</div>
			</section>
			<footer class="rc-footer">
				<div class="rc-wrap">Ricochey build web. Le jeu se lance sans quitter cette page.</div>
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
