// Génère tests/level_ref.json : l'EMPREINTE de référence des chunks, depuis le VRAI level.ts
// (transpilé), pour vérifier le port Godot core/level.gd. L'encodage des champs est IDENTIQUE à
// test_level.gd::_fp (côté GDScript). Régénérer après toute modif de web/src/core/level.ts :
//
//   cd godot/tests
//   npx --yes esbuild@0.21.5 genref.ts --bundle --platform=node --format=cjs --outfile=/tmp/gr.cjs
//   node /tmp/gr.cjs > level_ref.json
//
import { genChunk, hashSeed } from "../../web/src/core/level.ts";

const BK: Record<string, number> = { hole: 0, edge: 1, corner: 2, iris: 3, slide: 4, grow: 5 };
const OK: Record<string, number> = { brick: 0, bumper: 1, corner: 2, guillotine: 3 };
const PK = ["life", "bigger", "smaller", "glue", "slow", "multi", "twin", "pierce", "shield", "x2", "fast", "fog"];
const ax = (a: any) => (a === undefined ? -1 : a === "x" ? 0 : 1);
const bk = (k: any) => (k === undefined ? -1 : BK[k]);
const ok = (k: any) => (k === undefined ? -1 : OK[k]);
const pk = (k: any) => (k === undefined ? -1 : PK.indexOf(k));
const num = (v: any) => (v === undefined ? -1 : v);

function fp(s: number, seed: number): number[] {
  const c: any = genChunk(s, seed);
  const out: number[] = [c.gates.length, c.obstacles.length, c.powerups.length, c.magnets.length];
  for (const g of c.gates)
    out.push(g.z, g.holeX, g.holeY, g.holeW, g.holeH, g.opaque ? 1 : 0, g.bossWall ? 1 : 0,
      bk(g.kind), ax(g.axis), num(g.period), num(g.phase), num(g.amp), num(g.holeShape), g.label ? 1 : 0);
  for (const o of c.obstacles)
    out.push(o.z, o.x, o.y, o.w, o.h, ax(o.axis), num(o.amp), num(o.speed), num(o.phase),
      num(o.blinkSpeed), o.electric ? 1 : 0, o.track ? 1 : 0, num(o.hp), ok(o.kind),
      num(o.oshape), pk(o.drops), num(o.boss), num(o.hp0));
  for (const p of c.powerups) out.push(p.z, p.x, p.y, pk(p.kind), p.taken ? 1 : 0);
  for (const m of c.magnets) out.push(m.z, m.zr, m.side, m.strength);
  return out;
}

const seeds = [0, hashSeed("RICOCHEY")];
const stages = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 19, 20, 29, 30, 39, 40, 49, 50, 59, 60, 69, 70, 79, 80, 89, 90, 99];
const cases: any[] = [];
for (const seed of seeds) for (const s of stages) cases.push({ s, seed, fp: fp(s, seed) });
process.stdout.write(JSON.stringify({ cases }));
