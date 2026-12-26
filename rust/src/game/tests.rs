use super::*;
fn launch(x: f32, y: f32) -> Input {
    Input {
        x,
        y,
        action: true,
        held: false,
    }
}
fn block() -> Block {
    Block {
        x: 0.,
        y: 0.,
        z: 5.,
        hx: 1.,
        hy: 1.,
        hz: 0.25,
        kind: 1,
        hp: 1,
    }
}
fn ball(x: f32, y: f32, z: f32, vz: f32) -> Ball {
    Ball {
        x,
        y,
        z,
        vz,
        ..Ball::default()
    }
}

#[test]
fn no_backboard_after_crossing_an_open_gate() {
    let mut g = Game::new(0);
    g.view.blocks.clear();
    gate(&mut g.view, 6., 0., 0., 3., 3.);
    g.view.balls[0] = ball(0., 0., R, 11.5);
    g.view.phase = Phase::Play;
    for _ in 0..120 * 9 {
        g.step(Input::default());
        let b = g.view.balls[0];
        assert!(b.vz > 0. && g.view.hits.is_empty());
    }
    assert!(g.view.balls[0].z > 20.6 && g.view.travel > 60.);
}

#[test]
fn sweep_handles_moving_face_corner_and_high_speed() {
    let o = block();
    let b = ball(0., 0., 3., 500.);
    let (t, n) = contact::impact(b, o, [0., 0., -4.], 0., DT).unwrap();
    assert!((t - (4.75 - R - 3.) / 504.).abs() < 1e-6);
    assert_eq!(n, [0., 0., -1.]);
    // Un pavé simplement élargi de R produirait un faux choc dans ce coin.
    assert!(contact::impact(ball(1.25, 1.25, 3., 500.), o, [0.; 3], 0., DT).is_none());
    let (_, n) = contact::impact(ball(1.2, 1.2, 3., 500.), o, [0.; 3], 0., DT).unwrap();
    assert!(n[0] > 0.5 && n[1] > 0.5 && n[2] < 0.);
    let mut b = ball(0., 0., 4.75 - R, 11.);
    contact::reflect(&mut b, [0., 0., -1.], [0.; 3], 11.5);
    assert_eq!(b.vz, -11.);
    assert!(contact::impact(b, o, [0.; 3], 0., DT).is_none());
}

#[test]
fn earliest_contact_wins_even_if_blocks_are_unsorted() {
    let mut g = Game::new(0);
    g.view.blocks = vec![Block { z: 5.04, ..block() }, block()];
    let mut b = ball(0., 0., 4.38, 11.5);
    assert!(fly(&mut g.view, &mut b, &[[0.; 3]; 2], 11.5));
    assert!(b.vz < 0.);
    assert_eq!((g.view.blocks[0].hp, g.view.blocks[1].hp), (1, 0));
    assert_eq!(g.view.hits.len(), 1);
}

#[test]
fn opening_aim_and_real_return() {
    let mut g = Game::new(42);
    for _ in 0..120 {
        g.step(Input::default());
    }
    assert_eq!(g.view.travel, 0.);
    g.step(launch(0., 0.));
    let mut seen = false;
    for _ in 0..160 {
        g.step(Input::default());
        if g.view.balls[0].vz < 0. {
            if !seen {
                assert!(g.view.hits.iter().any(|e| e.kind == 1));
            }
            seen = true;
        }
    }
    assert!(seen && g.view.chain == 1 && g.view.balls[0].vx > 0.);
    let mut g = Game::new(42);
    g.step(launch(-1.5, 0.));
    for _ in 0..90 {
        g.step(Input {
            x: -1.5,
            ..Input::default()
        });
    }
    assert!(g.view.balls[0].vz > 0. && g.view.hits.is_empty());
}

#[test]
fn miss_never_returns_or_spends_spare_balls() {
    let mut g = Game::new(0);
    let v = &mut g.view;
    v.phase = Phase::Play;
    v.balls = vec![ball(3., 0., 0.01, -11.), ball(0., 0., 1., 11.)];
    g.step(Input::default());
    assert_eq!((g.view.balls.len(), g.view.lives), (1, 3));
    g.view.balls[0] = ball(-3., 0., 0.01, -11.);
    g.step(Input::default());
    assert!(g.view.balls.is_empty() && g.view.phase == Phase::Serve && g.view.lives == 2);
    for _ in 0..66 {
        g.step(Input::default());
    }
    assert!(g.view.balls.is_empty());
    g.step(Input::default());
    assert_eq!(g.view.balls[0].vz, 0.);
    g.view.phase = Phase::Play;
    g.view.lives = 1;
    g.view.blocks.retain(|o| o.kind == 3);
    g.view.blocks[0].z = 9.;
    g.view.balls[0] = ball(3., 0., 17.49, 11.);
    g.step(Input::default());
    assert!(g.view.balls.is_empty() && g.view.phase == Phase::Lost);
    g.view.comfort = true;
    g.view.bass = 0.4;
    g.step(launch(0., 0.));
    assert!(g.view.comfort && g.view.bass == 0.4 && g.view.phase == Phase::Serve);
}

#[test]
fn triples_charms_and_combo() {
    let mut g = Game::new(0);
    let v = &mut g.view;
    v.blocks.clear();
    v.items.clear();
    for _ in 0..3 {
        let mut b = ball(0.7, -0.6, R + 0.01, -11.);
        assert!(fly(v, &mut b, &[], 11.5));
        assert!(b.vx > 0. && b.vy < 0. && b.vz > 0.);
    }
    assert_eq!((v.items.len(), v.chain, v.score), (1, 3, 225));
    v.balls[0].vz = 11.;
    for kind in 0..=4 {
        v.items.push(Item {
            x: 0.,
            y: 0.,
            z: 0.01,
            kind,
        });
        pickups(v);
    }
    assert!(v.fire > 0. && v.wide > 0. && v.lives == 4 && v.balls.len() == 3);
    v.blocks.push(block());
    let mut b = ball(0., 0., 4.40, 11.5);
    assert!(fly(v, &mut b, &[[0.; 3]], 11.5));
    assert!(b.vz > 0. && v.blocks[0].hp == 0);
}

#[test]
fn eight_guardians_and_eleven_worlds() {
    let mut worlds = 0u16;
    for seed in 0..11 {
        let mut g = Game::new(seed);
        g.select(seed as u8);
        assert_eq!(g.view.world, seed as u8);
        let mut stages = 0u16;
        let mut hp = 0;
        for _ in 0..120 * 180 {
            let last = g.view.stage;
            let prev = g.view.travel;
            let before = g.view.boss_hp;
            g.step(g.auto());
            let v = &g.view;
            assert!(v.travel >= prev && v.balls.len() <= 3);
            stages |= 1 << (v.stage - 1);
            worlds |= 1 << v.world;
            if last != v.stage || before > v.boss_hp {
                hp += 1;
            }
            for b in &v.balls {
                assert!(b.x.abs() <= X - R + 0.001 && b.y.abs() <= Y - R + 0.001 && b.z >= 0.);
                assert!(b.vz.is_finite() && b.vx.is_finite() && b.vy.is_finite());
            }
            assert!(
                v.hits
                    .iter()
                    .all(|h| h.x.is_finite() && h.y.is_finite() && h.age < 0.71)
            );
            if matches!(v.phase, Phase::Won | Phase::Lost) {
                break;
            }
        }
        assert_eq!(g.view.phase, Phase::Won, "graine {seed}");
        assert_eq!(stages, 255);
        assert!(hp >= 8 && g.view.boss_hp == 0);
    }
    assert_eq!(worlds, 2047);
}

#[test]
fn edge_contact_waits_for_actual_glass() {
    let mut g = Game::new(0);
    let v = &mut g.view;
    v.blocks.clear();
    let mut b = ball(v.pw + 0.29, 0., R + 0.02, -11.);
    assert!(fly(v, &mut b, &[], 11.5));
    assert!(b.z > 0. && b.z < R && b.vz < 0.);
    for _ in 0..3 {
        assert!(fly(v, &mut b, &[], 11.5));
    }
    assert!(b.vz > 0. && v.chain == 1);
    let mut miss = ball(v.pw + 0.29, v.ph + 0.29, R + 0.02, -11.);
    assert!((0..6).any(|_| !fly(v, &mut miss, &[], 11.5)));
    assert!(miss.vz < 0. && v.chain == 1);
}

#[test]
fn serve_remembers_one_click_while_the_ball_is_absent() {
    let mut g = Game::new(0);
    g.view.phase = Phase::Play;
    g.view.balls[0] = ball(3., 0., 0.01, -11.);
    g.step(Input::default());
    g.step(launch(0., 0.));
    for _ in 0..65 {
        g.step(Input::default());
    }
    assert!(g.view.balls.is_empty() && g.view.phase == Phase::Serve);
    g.step(Input::default());
    assert_eq!(g.view.phase, Phase::Play);
    assert!(!g.pending_launch);
}

#[test]
fn material_shatters_or_grows_at_the_real_contact() {
    for ink in [5, 6] {
        let mut g = Game::resume(0, 2, 900);
        g.view.blocks.retain(|o| o.kind >= 5 || o.kind == 3);
        let tile = *g.view.blocks.iter().find(|o| o.kind == 5).unwrap();
        let count = g.view.blocks.len();
        let before = g.view.score;
        g.view.tint = ink;
        g.view.phase = Phase::Play;
        g.view.balls = vec![ball(tile.x, tile.y, tile.z - tile.hz - R - 0.001, 12.)];
        g.step(Input::default());
        let v = &g.view;
        if ink == 5 {
            assert!(v.balls[0].vz > 0. && v.blocks.len() < count && v.score > before);
            assert!(v.hits.iter().any(|e| e.kind == 7));
        } else {
            assert!(v.balls[0].vz < 0. && v.blocks.len() > count);
            let fresh = v.blocks.last().unwrap();
            assert!(fresh.hx < 0.1 && fresh.kind == 6);
            assert!(v.hits.iter().any(|e| e.kind == 6));
            let x = fresh.x;
            let y = fresh.y;
            for _ in 0..24 {
                g.step(Input::default());
            }
            assert!(
                g.view
                    .blocks
                    .iter()
                    .any(|o| o.kind == 6 && o.x == x && o.y == y && o.hx > 0.5)
            );
        }
    }
}

#[test]
fn retry_preserves_stage_and_score_without_farming_points() {
    let mut g = Game::resume(7, 7, 1500);
    g.view.score += 900;
    g.view.lives = 0;
    g.view.phase = Phase::Lost;
    g.view.comfort = true;
    let world = g.view.world;
    g.step(launch(0., 0.));
    assert_eq!(
        (g.view.stage, g.view.world, g.view.lives, g.view.score),
        (7, world, 3, 1500)
    );
    assert!(g.view.comfort && g.view.wide > 0. && g.view.phase == Phase::Serve);
    assert!(g.view.blocks.iter().any(|b| b.kind == 5));
}

#[test]
fn growth_leaves_two_open_cells_per_layer() {
    for stage in [2, 5, 7] {
        let mut g = Game::resume(3, stage, 0);
        let v = &mut g.view;
        v.tint = 5;
        let z = v.blocks.iter().find(|o| o.kind >= 5).unwrap().z;
        for _ in 0..64 {
            v.hits.clear();
            add(v, [-4., 0., z], 0);
            matter::advance(v, 0);
        }
        let count = v.blocks.iter().filter(|o| o.kind >= 5).count();
        assert!(count <= 48);
        assert!(
            v.blocks
                .iter()
                .all(|o| o.kind < 5 || o.z != z || o.x >= -1.6 || o.y.abs() > 0.1)
        );
    }
}

#[test]
fn derniere_vie_et_gardien_fissure() {
    let mut g = Game::resume(0, 8, 9000);
    g.view.lives = 2;
    g.view.phase = Phase::Play;
    g.view.balls = vec![ball(3., 0., 0.04, -14.)];
    g.step(Input::default());
    assert_eq!(g.view.lives, 1);
    for _ in 0..1200 {
        g.step(Input::default());
    }
    assert_eq!(g.view.wide, 8.);
    g.step(launch(0., 0.));
    assert_eq!(g.view.balls[0].vz, 11.5);
    assert_eq!(g.view.pw, 1.87);
    for hp in [3, 2, 1, 1] {
        g.view.phase = Phase::Lost;
        g.step(launch(0., 0.));
        assert_eq!(g.view.boss_hp, hp);
        assert_eq!(g.view.blocks.iter().find(|o| o.kind == 3).unwrap().hp, hp);
        assert_eq!(g.view.score, 9000);
    }
}
