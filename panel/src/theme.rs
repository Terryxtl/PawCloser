//! Colours of the desk: sage paper, cream key caps, charcoal fur, and the
//! orange of the Esc key for whatever is on.
use gpui::{Hsla, Rgba, SharedString, Window, WindowAppearance, rgb};
use raw_window_handle::{HasWindowHandle, RawWindowHandle};
use std::ffi::c_void;

#[derive(Clone, Copy)]
pub struct Theme {
    dark: bool,
    pub paper: Hsla,
    pub side: Hsla,
    pub card: Hsla,
    pub line: Hsla,
    pub key: Hsla,
    pub key_hover: Hsla,
    pub key_edge: Hsla,
    pub ink: Hsla,
    pub soft: Hsla,
    pub on: Hsla,
    pub on_hover: Hsla,
    pub on_edge: Hsla,
    pub on_ink: Hsla,
    pub off: Hsla,
    pub whisker: Hsla,
    pub rim: Hsla,
    pub rim_light: Hsla,
}

pub const MILK: u32 = 0xffecd2;
pub const ORANGE: u32 = 0xff8a30;

impl Theme {
    /// `choice` as in `State::theme`.
    pub fn of(choice: i32, appearance: WindowAppearance) -> Self {
        let dark = match choice {
            1 => false,
            2 => true,
            _ => matches!(appearance, WindowAppearance::Dark | WindowAppearance::VibrantDark),
        };
        let pick = |light: u32, night: u32| -> Hsla { rgb(if dark { night } else { light }).into() };
        Self {
            dark,
            paper: pick(0xe9ede0, 0x272120),
            side: pick(0xd5dcca, 0x312a29),
            card: pick(0xfaf6ea, 0x362e2c),
            line: pick(0xe8e0cd, 0x463c39),
            key: pick(0xf3e7d0, 0x4c413e),
            key_hover: pick(0xfbf1de, 0x5a4d49),
            key_edge: pick(0xd3bd99, 0x1f1a19),
            ink: pick(0x3d3232, 0xf8ebd8),
            soft: pick(0x75675f, 0xbdaa9b),
            on: rgb(ORANGE).into(),
            on_hover: rgb(0xff9b4c).into(),
            on_edge: rgb(0xc95f12).into(),
            on_ink: rgb(0x33211a).into(),
            off: pick(0xc9bda7, 0x5e514d),
            whisker: pick(0x3d3232, 0xffecd2),
            rim: pick(0x475263, 0x151a21),
            rim_light: pick(0xb3c7cc, 0x59687a),
        }
    }

    /// Give the title bar the colours of the sidebar below it. Windows 10 has
    /// no colours to set and only switches between its own light and dark.
    pub fn frame(&self, window: &Window) {
        let Ok(handle) = HasWindowHandle::window_handle(window) else { return };
        let RawWindowHandle::Win32(handle) = handle.as_raw() else { return };
        for (attribute, value) in [
            (DARK_MODE, u32::from(self.dark)),
            (CAPTION_COLOR, colorref(self.side)),
            (TEXT_COLOR, colorref(self.ink)),
        ] {
            unsafe { DwmSetWindowAttribute(handle.hwnd.get(), attribute, (&raw const value).cast(), 4) };
        }
    }
}

const DARK_MODE: u32 = 20;
const CAPTION_COLOR: u32 = 35;
const TEXT_COLOR: u32 = 36;

#[link(name = "dwmapi")]
unsafe extern "system" {
    fn DwmSetWindowAttribute(window: isize, attribute: u32, value: *const c_void, size: u32) -> i32;
}

/// 0x00BBGGRR, the order Windows uses.
fn colorref(colour: Hsla) -> u32 {
    let c = Rgba::from(colour);
    let part = |v: f32| (v * 255.).round() as u32;
    part(c.b) << 16 | part(c.g) << 8 | part(c.r)
}

/// The interface font Windows uses for the language. Same list as the installer.
pub fn font(language: i32) -> SharedString {
    match language {
        1 => "Microsoft YaHei UI",
        2 => "Microsoft JhengHei UI",
        4 => "Yu Gothic UI",
        5 => "Malgun Gothic",
        _ => "Segoe UI",
    }
    .into()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn choice_wins_over_windows() {
        use WindowAppearance::{Dark, Light};
        for (choice, appearance, dark) in
            [(0, Light, false), (0, Dark, true), (1, Dark, false), (2, Light, true)]
        {
            assert_eq!(Theme::of(choice, appearance).dark, dark);
        }
    }

    #[test]
    fn title_bar_matches_the_sidebar() {
        assert_eq!(colorref(Theme::of(1, WindowAppearance::Light).side), 0xcadcd5);
        assert_eq!(colorref(Theme::of(2, WindowAppearance::Light).side), 0x292a31);
    }
}
