//! The line protocol with the cat. The host owns every setting: this side
//! shows the last state it was sent and asks for changes by value.
use serde::Deserialize;
use std::{collections::HashMap, io::Write, sync::OnceLock};

#[derive(Deserialize, Default)]
#[serde(default)]
pub struct Message {
    pub language: i32,
    pub text: Option<HashMap<String, String>>,
    pub coats: Vec<Coat>,
    pub state: Option<State>,
    pub raise: bool,
}

/// Colours are 0xRRGGBB, straight from `npr::breeds`.
#[derive(Deserialize, Clone, Copy)]
pub struct Coat {
    pub base: u32,
    pub mark: u32,
    pub patch: u32,
    pub left: u32,
    pub right: u32,
    pub pattern: u8,
    /// 0 none, 1 white and lopsided, 2 white blaze, 3 a lighter shade.
    pub muzzle: u8,
    pub dark_nose: bool,
    pub sock: bool,
    pub cheek: i32,
    pub ear: i32,
}

#[derive(Deserialize, Clone)]
pub struct Cat {
    pub id: usize,
    pub name: String,
    pub breed: String,
    pub away: bool,
}

#[derive(Deserialize, Clone)]
pub struct Screen {
    pub number: i32,
    pub width: i32,
    pub height: i32,
    pub primary: bool,
    pub current: bool,
}

#[derive(Deserialize, Clone)]
pub struct State {
    pub cats: Vec<Cat>,
    pub resident: usize,
    pub changing: bool,
    pub minutes: i32,
    pub animated: bool,
    pub cat_volume: i32,
    pub working: bool,
    pub quiet: bool,
    pub sync: bool,
    pub keys: bool,
    pub music: bool,
    #[serde(default)]
    pub dj: bool,
    pub music_missing: bool,
    pub typing: bool,
    pub autonomy: bool,
    pub approach: bool,
    pub calm: bool,
    pub frequency: i32,
    pub camera: bool,
    pub device: i32,
    pub cameras: Vec<(String, i32)>,
    pub sensitivity: i32,
    pub mirror: bool,
    pub purr: bool,
    pub gestures: Vec<bool>,
    pub sound: bool,
    pub tone: i32,
    pub key_volume: i32,
    pub mouse_volume: i32,
    pub scale: i32,
    pub pass: bool,
    pub fullscreen: i32,
    pub apps: Vec<String>,
    pub stream: i32,
    pub standard: i32,
    pub board: i32,
    pub screens: Vec<Screen>,
    pub language: i32,
    /// 0 follows Windows, 1 light, 2 dark.
    pub theme: i32,
    pub startup: bool,
    pub gpu: i32,
    pub saver: bool,
    pub gpu_name: String,
    pub measuring: bool,
    pub measured: bool,
}

static HOST: OnceLock<u32> = OnceLock::new();

pub fn set_host(id: u32) {
    let _ = HOST.set(id);
}

#[link(name = "user32")]
unsafe extern "system" {
    fn AllowSetForegroundWindow(process: u32) -> i32;
}

/// Ask for a change. The answer is the next state, or none if it was refused.
pub fn send(request: impl AsRef<str>) {
    // The cat may answer with a question of its own, which has to come up in
    // front of this window.
    if let Some(id) = HOST.get() {
        unsafe { AllowSetForegroundWindow(*id) };
    }
    let mut line = request.as_ref().replace(['\r', '\n'], " ");
    line.push('\n');
    let mut out = std::io::stdout().lock();
    // A broken pipe means the cat is gone, and so is this window in a moment.
    let _ = out.write_all(line.as_bytes()).and_then(|_| out.flush());
}
