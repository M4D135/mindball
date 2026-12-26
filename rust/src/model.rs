// Contrat de la version native en Rust. Unités du jeu exprimées en mètres.
// Centre de visée x,y = 0,0. x positif à droite, y positif vers le haut.
// z positif vers le fond, plan de la vitre = 0. Le moteur ramène le décor vers 0.
pub const X: f32 = 4.62; // demi-largeur
pub const Y: f32 = 2.60; // demi-hauteur
pub const R: f32 = 0.33; // rayon boule
#[derive(Clone, Copy, Debug, Default)]
pub struct Ball {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub vx: f32,
    pub vy: f32,
    pub vz: f32,
}
#[derive(Clone, Copy, Debug)]
pub struct Block {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub hx: f32,
    pub hy: f32,
    pub hz: f32,
    pub kind: u8,
    pub hp: u8,
}
// kind 0 solide, 1 cassable, 2 mobile, 3 gardien, 4 cible. hx,hy,hz demi-tailles, z centre
#[derive(Clone, Copy, Debug)]
pub struct Item {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub kind: u8,
} // élargir, triple, feu, souffle, éclat
#[derive(Clone, Copy, Debug)]
pub struct Impact {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub age: f32,
    pub kind: u8,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Phase {
    Serve,
    Play,
    Won,
    Lost,
}
#[derive(Clone, Copy, Debug, Default)]
pub struct Input {
    pub x: f32,
    pub y: f32,
    pub action: bool,
    pub held: bool,
}
pub struct View {
    pub t: f32,
    pub travel: f32,
    pub stage: u8,
    pub world: u8,
    pub phase: Phase, // stage 1..8 world 0..10
    pub score: u32,
    pub lives: u8,
    pub chain: u32,
    pub boss_hp: u8,
    pub tint: u8, // 0 neutre, 5 cyan, 6 ambre
    pub px: f32,
    pub py: f32,
    pub pw: f32,
    pub ph: f32, // pw, ph = demi-tailles
    pub balls: Vec<Ball>,
    pub blocks: Vec<Block>,
    pub items: Vec<Item>,
    pub hits: Vec<Impact>,
    pub fire: f32,
    pub wide: f32,
    pub comfort: bool,
    pub bass: f32,
}
