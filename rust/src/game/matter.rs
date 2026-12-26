//! Les veines vivent dans la même liste que les obstacles. Les nouvelles cases
//! sont posées entre deux pas de simulation, après le dernier contact multiballe.
use super::*;

const DX: f32 = 1.54;
const DY: f32 = 1.69;
const HALF: f32 = 0.709;
const MAX: usize = 48;

pub(super) fn corridor(v: &mut View, offset: f32) {
    for plane in 0..3 {
        let z = offset + 20. + 11. * plane as f32;
        for row in 0..3 {
            for col in 0..6 {
                if free(plane, row, col) {
                    continue;
                }
                let pattern = match v.stage {
                    2 => col == 2 || col == 3 || row == 1,
                    5 => ((row + col + plane) % 3) != 0,
                    _ => row != 1 || (col + plane) % 2 == 0,
                };
                if !pattern {
                    continue;
                }
                let kind = if ((col / 2 + plane + row / 2) % 2) == 0 {
                    5
                } else {
                    6
                };
                wall(v, at(row, col, z), [HALF, HALF, 0.42], kind, 1);
            }
        }
    }
}
// Une ouverture de deux cases qui serpente d'une couche à la suivante.
fn free(plane: i32, row: i32, col: i32) -> bool {
    let start = [0, 4, 2][plane as usize];
    row == 1 && col >= start && col < start + 2
}
fn at(row: i32, col: i32, z: f32) -> V {
    [(col as f32 - 2.5) * DX, (row as f32 - 1.) * DY, z]
}
pub(super) fn aim(x: f32) -> u8 {
    if x <= 0. { 5 } else { 6 }
}
pub(super) fn light(v: &mut View) {
    let active = v.blocks.iter().any(|o| o.kind >= 5 && o.z < 28.);
    if !active {
        v.tint = 0
    } else if v.tint == 0 || v.phase == Phase::Serve {
        v.tint = aim(v.px)
    }
}
fn near(b: &Ball, x: f32, y: f32, z: f32, h: f32) -> bool {
    (b.x - x).abs() <= h + R + 0.02
        && (b.y - y).abs() <= h + R + 0.02
        && (b.z - z).abs() <= 0.42 + R + 0.02
}
fn grow(v: &mut View, p: V, ink: u8) {
    if v.blocks.iter().filter(|o| o.kind >= 5).count() >= MAX {
        return;
    }
    let Some(z) = v
        .blocks
        .iter()
        .filter(|o| o.kind >= 5 && o.z > 5. && o.z < 27.)
        .map(|o| o.z)
        .min_by(|a, b| (p[2] - a).abs().total_cmp(&(p[2] - b).abs()))
    else {
        return;
    };
    if (p[2] - z).abs() > 6. {
        return;
    }
    let Some(boss) = v.blocks.iter().find(|o| o.kind == 3) else {
        return;
    };
    let end = if v.stage >= 3 { 74. } else { 65. };
    let plane = ((z - boss.z + end - 20.) / 11.).round().clamp(0., 2.) as i32;
    let mut best = None;
    let mut cost = f32::MAX;
    for row in 0..3 {
        for col in 0..6 {
            if free(plane, row, col) {
                continue;
            }
            let [x, y, _] = at(row, col, z);
            if v.blocks.iter().any(|o| {
                (o.z - z).abs() < 0.5 && (o.x - x).abs() < DX * 0.5 && (o.y - y).abs() < DY * 0.5
            }) || v.balls.iter().any(|b| near(b, x, y, z, HALF))
            {
                continue;
            }
            let d = (x - p[0]).powi(2) + (y - p[1]).powi(2);
            if d < cost {
                cost = d;
                best = Some([x, y, z]);
            }
        }
    }
    if let Some(q) = best {
        wall(v, q, [0.085, 0.085, 0.42], ink, 1);
        add(v, q, ink);
    }
}

pub(super) fn advance(v: &mut View, first: usize) {
    if v.tint == 0 {
        return;
    }
    for o in &mut v.blocks {
        if o.kind < 5 || o.z < 5.2 || o.hx >= HALF {
            continue;
        }
        let r = (o.hx + 2.35 * DT).min(HALF);
        if !v.balls.iter().any(|b| near(b, o.x, o.y, o.z, r)) {
            o.hx = r;
            o.hy = r;
        }
    }
    let end = v.hits.len();
    for i in first..end {
        let h = v.hits[i];
        // 10 et 11 sont uniquement des demandes internes de pousse, transformées
        // en un contact ordinaire avant que l'image et le son ne lisent la vue.
        let ink = match h.kind {
            0 => v.tint,
            10 | 11 => {
                v.hits[i].kind = 1;
                h.kind - 5
            }
            _ => continue,
        };
        grow(v, [h.x, h.y, h.z], ink);
    }
}
pub(super) fn strike(v: &mut View, i: usize, b: &mut Ball, n: V, motion: V, speed: f32) {
    let o = v.blocks[i];
    if o.kind != v.tint && v.fire <= 0. {
        contact::reflect(b, n, motion, speed);
        add(v, spot(*b), 5 + v.tint);
        return;
    }
    // Le tir traverse et ouvre les voisins de même teinte, jusqu'à quatre par tir.
    let mut opened = [o; 4];
    let mut total = 1;
    v.blocks[i].hp = 0;
    let mut cursor = 0;
    while cursor < total && total < 4 {
        let origin = opened[cursor];
        cursor += 1;
        for tile in &mut v.blocks {
            if tile.kind != o.kind || tile.hp == 0 || (tile.z - o.z).abs() > 0.05 {
                continue;
            }
            let distance = (tile.x - origin.x).abs() / DX + (tile.y - origin.y).abs() / DY;
            if distance < 1.01 {
                tile.hp = 0;
                opened[total] = *tile;
                total += 1;
                if total == 4 {
                    break;
                }
            }
        }
    }
    for q in &opened[..total] {
        add(v, [q.x, q.y, q.z], q.kind + 2);
    }
    v.score += 90 * total as u32;
    if total >= 3 {
        v.items.push(Item {
            x: o.x,
            y: o.y,
            z: o.z,
            kind: if v.lives < 3 { 3 } else { 0 },
        });
    }
}
