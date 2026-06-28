// Génère tests/stagecode_ref.json : référence des codes de stage depuis le VRAI stagecode.ts
// (transpilé), pour vérifier le port Godot core/stagecode.gd. Régénérer après toute modif de
// web/src/core/stagecode.ts :
//
//   cd godot/tests
//   npx --yes esbuild@0.21.5 genref_stagecode.ts --bundle --platform=node --format=cjs --outfile=/tmp/grsc.cjs
//   node /tmp/grsc.cjs > stagecode_ref.json
//
import { encodeStageCode } from "../../web/src/core/stagecode.ts";
import { hashSeed } from "../../web/src/core/level.ts";

const seeds = [0, hashSeed("RICOCHEY")];
const indices = [0, 1, 2, 5, 9, 42, 99, 100, 999];
const cases: any[] = [];
for (const seed of seeds)
  for (const index of indices)
    cases.push({ seed, index, code: encodeStageCode(seed, index) });
process.stdout.write(JSON.stringify({ cases }));
