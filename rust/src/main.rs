#![cfg_attr(target_os = "windows", windows_subsystem = "windows")]
mod album;
mod audio;
mod bonus;
use bonus::Bonus;
mod checks;
mod game;
mod hud;
mod model;
mod render;

use game::Game;
use gilrs::{Axis, Button, EventType, Gilrs};
use hud::Overlay;
use model::{Input, Phase, X, Y};
use std::{
    path::PathBuf,
    rc::Rc,
    time::{Duration, Instant},
};
use winit::{
    application::ApplicationHandler,
    dpi::LogicalSize,
    event::{ElementState, MouseButton, WindowEvent},
    event_loop::{ActiveEventLoop, ControlFlow, EventLoop},
    keyboard::{KeyCode, PhysicalKey},
    window::{Fullscreen, Window, WindowId},
};

const DT: f64 = 1. / 120.;
const FRAME: Duration = Duration::from_nanos(16_666_667);
type Surface = softbuffer::Surface<Rc<Window>, Rc<Window>>;
struct Display {
    window: Rc<Window>,
    surface: Surface,
    pixels: Vec<u32>,
}
fn viewport(w: usize, h: usize) -> (usize, usize) {
    let ratio = (1280. / w as f64).min(800. / h as f64).min(1.);
    (
        ((w as f64 * ratio).round() as usize).max(1),
        ((h as f64 * ratio).round() as usize).max(1),
    )
}
impl Display {
    fn show(
        &mut self,
        game: &Game,
        bonus: &Bonus,
        ui: Overlay,
    ) -> Result<(), softbuffer::SoftBufferError> {
        let size = self.window.inner_size();
        let (Some(width), Some(height)) = (
            std::num::NonZeroU32::new(size.width),
            std::num::NonZeroU32::new(size.height),
        ) else {
            return Ok(());
        };
        self.surface.resize(width, height)?;
        let (ow, oh) = (size.width as usize, size.height as usize);
        let (w, h) = viewport(ow, oh);
        self.pixels.resize(w * h, 0);
        if ui.album { /* la collection remplit le tampon */
        } else if ui.bonus {
            bonus.draw(&mut self.pixels, w, h);
        } else {
            render::draw(&mut self.pixels, w, h, &game.view);
        }
        hud::draw(&mut self.pixels, w, h, &game.view, ui);
        let mut b = self.surface.buffer_mut()?;
        if (ow, oh) == (w, h) {
            b.copy_from_slice(&self.pixels)
        } else {
            let step = (w << 20) / ow;
            for (y, row) in b.chunks_exact_mut(ow).enumerate() {
                let source = &self.pixels[y * h / oh * w..];
                for (x, p) in row.iter_mut().enumerate() {
                    *p = source[(x * step) >> 20];
                }
            }
        }
        self.window.pre_present_notify();
        b.present()
    }
}
fn profile() -> Option<PathBuf> {
    let root = if cfg!(windows) {
        PathBuf::from(std::env::var_os("LOCALAPPDATA")?)
    } else {
        PathBuf::from(std::env::var_os("HOME")?).join("Library/Application Support")
    };
    Some(root.join("TripRust").join("profil.txt"))
}
fn load() -> (Overlay, bool) {
    let data = profile()
        .and_then(|p| std::fs::read_to_string(p).ok())
        .unwrap_or_default();
    decode(&data)
}
fn decode(data: &str) -> (Overlay, bool) {
    let mut ui = Overlay {
        welcome: true,
        ..Overlay::default()
    };
    let comfort;
    {
        let mut lines = data.lines();
        ui.best = lines
            .next()
            .and_then(|v| v.parse().ok())
            .unwrap_or_default();
        ui.muted = lines.next() == Some("0");
        comfort = lines.next() != Some("0");
        ui.stones = lines
            .next()
            .and_then(|v| v.parse().ok())
            .unwrap_or_default();
        ui.selected = (ui.stones.count_ones() as u8).saturating_sub(1);
        ui.stage = lines
            .next()
            .and_then(|v| v.parse().ok())
            .unwrap_or(1)
            .clamp(1, 8);
        ui.points = lines
            .next()
            .and_then(|v| v.parse().ok())
            .unwrap_or(0)
            .min(100_000_000);
        ui.seed = lines
            .next()
            .and_then(|v| v.parse().ok())
            .unwrap_or_default();
    }
    (ui, comfort)
}
fn encode(ui: Overlay, comfort: bool) -> String {
    format!(
        "{}\n{}\n{}\n{}\n{}\n{}\n{}\n",
        ui.best,
        u8::from(!ui.muted),
        u8::from(comfort),
        ui.stones,
        ui.stage,
        ui.points,
        ui.seed
    )
}
fn save(ui: Overlay, comfort: bool) {
    if let Some(p) = profile() {
        if let Some(dir) = p.parent() {
            let _ = std::fs::create_dir_all(dir);
        }
        let tmp = p.with_extension("tmp");
        if std::fs::write(&tmp, encode(ui, comfort)).is_ok() {
            let _ = std::fs::rename(tmp, p);
        }
    }
}
struct App {
    pilot: Option<u32>,
    display: Option<Display>,
    audio: audio::Audio,
    pad: Option<Gilrs>,
    game: Game,
    bonus: Bonus,
    ui: Overlay,
    input: Input,
    arrows: [bool; 4],
    held: [bool; 3],
    last: Instant,
    next: Instant,
    acc: f64,
    dirty: bool,
    focused: bool,
}
impl App {
    fn new(pilot: bool) -> Self {
        let now = Instant::now();
        let (ui, comfort) = if pilot {
            (Overlay::default(), false)
        } else {
            load()
        };
        let mut game = Game::resume(ui.seed, ui.stage, ui.points);
        game.view.comfort = comfort;
        game.step(Input::default());
        Self {
            pilot: pilot.then_some(0),
            display: None,
            audio: audio::Audio::open(),
            pad: Gilrs::new().ok(),
            game,
            bonus: Bonus::new(0),
            ui,
            input: Input::default(),
            arrows: [false; 4],
            held: [false; 3],
            last: now,
            next: now,
            acc: 0.,
            dirty: true,
            focused: true,
        }
    }
    fn running(&self) -> bool {
        self.pilot.is_some()
            || (!self.ui.paused && !self.ui.welcome && self.focused && !self.ui.album)
    }
    fn reset(&mut self) {
        let comfort = self.game.view.comfort;
        self.ui.best = self.ui.best.max(self.game.view.score);
        self.ui.reward = 0.;
        self.game = Game::resume(self.ui.seed, self.ui.stage, self.ui.points);
        self.bonus = Bonus::new(0);
        self.game.view.comfort = comfort;
        self.game.step(Input::default());
        self.ui.welcome = false;
        self.ui.paused = false;
        self.clear_input();
    }
    fn clear_input(&mut self) {
        self.arrows.fill(false);
        self.held.fill(false);
        self.input.action = false;
        self.input.held = false;
        self.acc = 0.;
        self.last = Instant::now();
        self.dirty = true;
    }
    fn pause(&mut self) {
        if self.ui.welcome {
            return;
        }
        self.ui.paused = !self.ui.paused;
        self.clear_input();
        self.game.view.bass = self
            .audio
            .sync(&self.game.view, self.ui.paused, self.ui.muted);
    }
    fn album(&mut self) {
        if self.ui.album
            || self.ui.paused
            || self.ui.welcome
            || matches!(self.game.view.phase, Phase::Lost | Phase::Won)
        {
            self.ui.album = !self.ui.album;
            self.clear_input();
        }
    }
    fn action(&mut self, idx: usize, on: bool) {
        if self.ui.album {
            if on {
                self.album();
            }
            return;
        }
        if on && !self.held[idx] && self.focused {
            if self.ui.paused {
                self.pause();
                return;
            }
            self.ui.welcome = false;
            self.input.action = true;
        }
        self.held[idx] = on;
        self.dirty = true;
    }
    fn key(&mut self, code: KeyCode, on: bool, el: &ActiveEventLoop) {
        self.dirty = true;
        use KeyCode::*;
        if self.ui.album {
            if on {
                match code {
                    KeyA | Escape | Space | Enter => self.album(),
                    KeyM => {
                        self.ui.muted = !self.ui.muted;
                        save(self.ui, self.game.view.comfort);
                    }
                    ArrowLeft => self.ui.selected = (self.ui.selected + 7) % 8,
                    ArrowRight => self.ui.selected = (self.ui.selected + 1) % 8,
                    _ => {}
                }
            }
            return;
        }
        match code {
            KeyA if on => self.album(),
            ArrowLeft => self.arrows[0] = on,
            ArrowRight => self.arrows[1] = on,
            ArrowDown => self.arrows[2] = on,
            ArrowUp => self.arrows[3] = on,
            Space | Enter => self.action(0, on),
            Escape | KeyP if on => self.pause(),
            KeyC if on => {
                self.game.view.comfort = !self.game.view.comfort;
                save(self.ui, self.game.view.comfort);
            }
            KeyM if on => {
                self.ui.muted = !self.ui.muted;
                save(self.ui, self.game.view.comfort);
            }
            KeyB if on && (self.ui.paused || self.ui.welcome) => {
                self.ui.bonus = !self.ui.bonus;
                self.reset();
            }
            KeyQ if on && (self.ui.paused || self.ui.welcome) => el.exit(),
            KeyR if on && !self.ui.welcome => self.reset(),
            F11 if on => {
                if let Some(d) = &self.display {
                    d.window.set_fullscreen(
                        d.window
                            .fullscreen()
                            .is_none()
                            .then_some(Fullscreen::Borderless(None)),
                    );
                }
            }
            _ => {}
        }
    }
    fn gamepad(&mut self) {
        while let Some(e) = self.pad.as_mut().and_then(Gilrs::next_event) {
            if !self.focused {
                continue;
            }
            if self.ui.album {
                match e.event {
                    EventType::ButtonPressed(Button::DPadLeft, _) => {
                        self.ui.selected = (self.ui.selected + 7) % 8
                    }
                    EventType::ButtonPressed(Button::DPadRight, _) => {
                        self.ui.selected = (self.ui.selected + 1) % 8
                    }
                    EventType::ButtonPressed(_, _) => self.album(),
                    _ => {}
                }
                self.dirty = true;
                continue;
            }
            match e.event {
                EventType::ButtonPressed(Button::East, _) => self.album(),
                EventType::ButtonPressed(Button::South, _) => self.action(2, true),
                EventType::ButtonReleased(Button::South, _) | EventType::Disconnected => {
                    self.action(2, false)
                }
                EventType::ButtonPressed(Button::West, _) if self.ui.paused || self.ui.welcome => {
                    self.ui.bonus = !self.ui.bonus;
                    self.reset();
                }
                EventType::ButtonPressed(Button::Start, _) => self.pause(),
                EventType::ButtonPressed(Button::North, _) => {
                    self.game.view.comfort = !self.game.view.comfort;
                    self.dirty = true;
                }
                _ => (),
            }
        }
    }
    fn tick(&mut self) {
        if self.pilot.is_some() {
            self.game.step(self.game.auto());
            return;
        }
        let mut dx = i32::from(self.arrows[1]) as f32 - i32::from(self.arrows[0]) as f32;
        let mut dy = i32::from(self.arrows[3]) as f32 - i32::from(self.arrows[2]) as f32;
        if let Some(pad) = &self.pad {
            for (_, p) in pad.gamepads() {
                let (a, b) = (p.value(Axis::LeftStickX), p.value(Axis::LeftStickY));
                if a * a + b * b > 0.025 {
                    dx = a;
                    dy = b;
                    break;
                }
            }
        }
        if dx != 0. {
            self.input.x =
                (self.input.x + dx * 0.107).clamp(self.game.view.pw - X, X - self.game.view.pw);
        }
        if dy != 0. {
            self.input.y =
                (self.input.y + dy * 0.084).clamp(self.game.view.ph - Y, Y - self.game.view.ph);
        }
        self.input.held = self.held.iter().any(|b| *b);
        if self.ui.bonus {
            self.bonus.step(self.input);
            self.input.action = false;
            self.game.view.world = 4;
            self.game.view.t += DT as f32;
            self.game.view.chain = self.bonus.score() / 100;
            return;
        }
        let prev = self.game.view.phase;
        let stage = self.game.view.stage;
        self.game.step(self.input);
        self.ui.reward = (self.ui.reward - DT as f32).max(0.);
        let won = prev != Phase::Won && self.game.view.phase == Phase::Won;
        if stage < self.game.view.stage || won {
            let bit = 1 << (stage - 1);
            if self.ui.stones & bit == 0 {
                self.ui.reward = 2.1;
            }
            self.ui.stones |= bit;
            self.ui.selected = stage - 1;
            self.ui.stage = if won { 1 } else { self.game.view.stage };
            self.ui.seed = if won {
                self.game.seed.wrapping_add(1)
            } else {
                self.game.seed
            };
            self.ui.points = if won { 0 } else { self.game.checkpoint };
            self.ui.best = self.ui.best.max(self.game.view.score);
            save(self.ui, self.game.view.comfort);
        }
        if prev != self.game.view.phase && matches!(self.game.view.phase, Phase::Lost | Phase::Won)
        {
            self.ui.best = self.ui.best.max(self.game.view.score);
            save(self.ui, self.game.view.comfort);
        }
        self.input.action = false;
    }
    fn paint(&mut self, el: &ActiveEventLoop) {
        let now = Instant::now();
        if self.ui.album {
            self.ui.spin += (now - self.last).as_secs_f32().min(0.10);
        }
        if self.running() {
            self.acc += (now - self.last).as_secs_f64().min(0.10);
            while self.acc >= DT {
                self.tick();
                self.acc -= DT;
            }
        }
        self.last = now;
        if self.ui.album && self.focused && self.ui.stones & (1 << self.ui.selected) != 0 {
            self.audio
                .listen(game::ROUTE[self.ui.selected as usize], self.ui.muted);
        } else {
            self.game.view.bass = self
                .audio
                .sync(&self.game.view, !self.running(), self.ui.muted);
        }
        let visible = !self.running() || matches!(self.game.view.phase, Phase::Lost | Phase::Won);
        if let Some(d) = &mut self.display {
            d.window.set_cursor_visible(visible);
            if let Err(e) = d.show(&self.game, &self.bonus, self.ui) {
                eprintln!("Affichage indisponible {e}");
                el.exit();
            }
        }
        if let Some(n) = &mut self.pilot {
            *n += 1;
            if *n >= 120 {
                el.exit()
            }
        }
        self.dirty = false;
    }
}
impl ApplicationHandler for App {
    fn resumed(&mut self, el: &ActiveEventLoop) {
        if self.display.is_some() {
            return;
        }
        let attr = Window::default_attributes()
            .with_title("Trip")
            .with_inner_size(LogicalSize::new(1152., 648.))
            .with_min_inner_size(LogicalSize::new(480., 300.));
        let window = Rc::new(el.create_window(attr).expect("Fenêtre Trip"));
        let ctx = softbuffer::Context::new(window.clone()).expect("Contexte graphique");
        let surface = Surface::new(&ctx, window.clone()).expect("Surface graphique");
        self.display = Some(Display {
            window,
            surface,
            pixels: vec![],
        });
        self.dirty = true;
    }
    fn window_event(&mut self, el: &ActiveEventLoop, _: WindowId, e: WindowEvent) {
        match e {
            WindowEvent::CloseRequested => el.exit(),
            WindowEvent::Resized(_) => self.dirty = true,
            WindowEvent::Focused(f) => {
                if !f && self.running() && self.pilot.is_none() {
                    self.pause()
                }
                self.focused = f;
                self.clear_input();
            }
            WindowEvent::KeyboardInput { event, .. } if !event.repeat => {
                if let PhysicalKey::Code(code) = event.physical_key {
                    let logical = event
                        .logical_key
                        .to_text()
                        .unwrap_or("")
                        .to_ascii_lowercase();
                    let code = match logical.as_str() {
                        "q" => KeyCode::KeyQ,
                        "a" => KeyCode::KeyA,
                        "m" => KeyCode::KeyM,
                        _ if matches!(code, KeyCode::KeyA | KeyCode::KeyQ | KeyCode::KeyM)
                            && !logical.is_empty() =>
                        {
                            return;
                        }
                        _ => code,
                    };
                    self.key(code, event.state == ElementState::Pressed, el)
                }
            }
            WindowEvent::MouseInput {
                button: MouseButton::Left,
                state,
                ..
            } => self.action(1, state.is_pressed()),
            WindowEvent::MouseInput {
                button: MouseButton::Right,
                state: ElementState::Pressed,
                ..
            } => {
                if self.ui.album {
                    self.album()
                } else {
                    self.pause()
                }
            }
            WindowEvent::CursorMoved { position, .. } if !self.ui.paused => {
                if let Some(d) = &self.display {
                    let s = d.window.inner_size();
                    let (x, y) = (s.width as f32 * 0.5, s.height as f32 * 0.5);
                    let z = (x / X).min(y / Y).max(1.);
                    self.input.x = (position.x as f32 - x) / z;
                    self.input.y = (y - position.y as f32) / z;
                }
            }
            WindowEvent::RedrawRequested => self.paint(el),
            _ => (),
        }
    }
    fn about_to_wait(&mut self, el: &ActiveEventLoop) {
        self.gamepad();
        let now = Instant::now();
        if self.dirty || now >= self.next {
            if (self.dirty
                || self.running()
                || (self.ui.album && self.focused && !self.game.view.comfort))
                && let Some(d) = &self.display
            {
                d.window.request_redraw();
            }
            self.next = now
                + if self.focused {
                    FRAME
                } else {
                    Duration::from_millis(150)
                };
        }
        el.set_control_flow(ControlFlow::WaitUntil(self.next));
    }
    fn exiting(&mut self, _: &ActiveEventLoop) {
        if self.pilot.is_some() {
            return;
        }
        self.ui.best = self.ui.best.max(self.game.view.score);
        save(self.ui, self.game.view.comfort);
    }
}
fn main() {
    let mut args = std::env::args_os().skip(1);
    let arg = args.next();
    if arg.as_deref() == Some(std::ffi::OsStr::new("--controle")) {
        checks::run(args.next().map(PathBuf::from)).expect("Contrôle du jeu");
        return;
    }
    let event_loop = EventLoop::new().expect("Bureau indisponible");
    event_loop
        .run_app(&mut App::new(
            arg.as_deref() == Some(std::ffi::OsStr::new("--pilote")),
        ))
        .expect("Boucle du jeu");
}

#[cfg(test)]
mod profile_tests {
    use super::*;
    #[test]
    fn score_cristaux_et_reprise_apres_fermeture() {
        let ui = Overlay {
            best: 5000,
            points: 1800,
            stage: 4,
            stones: 7,
            seed: 109,
            muted: true,
            ..Overlay::default()
        };
        let (saved, comfort) = decode(&encode(ui, false));
        assert_eq!(
            (
                saved.best,
                saved.points,
                saved.stage,
                saved.stones,
                saved.seed
            ),
            (5000, 1800, 4, 7, 109)
        );
        assert!(!comfort && saved.muted && saved.welcome);
        let g = Game::resume(saved.seed, saved.stage, saved.points);
        assert_eq!(g.view.stage, 4);
        assert_eq!(g.view.score, 1800);
    }
    #[test]
    fn ancien_profil_et_donnees_incompletes() {
        let (ui, c) = decode("5690\n1\n1\n");
        assert!(c && ui.stage == 1 && ui.stones == 0 && ui.best == 5690);
        let (ui, c) = decode("abc\n0\n???\n1000\n0\n4294967295");
        assert!(c && ui.stage == 1 && ui.stones == 0 && ui.points <= 100_000_000);
    }
}
