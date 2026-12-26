//! Colours of the desk: sage paper, cream cards, charcoal fur. The orange of
//! the Esc key marks what is on, and nothing else.
use gpui::{
    App, BoxShadow, FontFeatures, Hsla, Rgba, SharedString, Styled, Window, WindowAppearance, px, rgb,
};
use raw_window_handle::{HasWindowHandle, RawWindowHandle};
use std::{ffi::c_void, sync::Arc};

#[derive(Clone, Copy)]
pub struct Theme {
    pub dark: bool,
    pub paper: Hsla,
    pub side: Hsla,
    pub card: Hsla,
    /// The hairline around a card and between its rows.
    pub line: Hsla,
    /// Sunk below a card: fields, troughs and quiet buttons.
    pub well: Hsla,
    pub well_hover: Hsla,
    /// Around a quiet button, which may lie on the bare page.
    pub edge: Hsla,
    /// Lifted out of a well: the chosen segment and open lists.
    pub raised: Hsla,
    pub ink: Hsla,
    pub soft: Hsla,
    pub on: Hsla,
    pub on_hover: Hsla,
    pub on_ink: Hsla,
    pub off: Hsla,
    pub off_hover: Hsla,
    pub whisker: Hsla,
    shadow: Hsla,
}

pub const MILK: u32 = 0xffecd2;
pub const ORANGE: u32 = 0xf5842f;

impl Theme {
    /// `choice` as in `State::theme`.
    pub fn of(choice: i32, appearance: WindowAppearance) -> Self {
        let dark = match choice {
            1 => false,
            2 => true,
            _ => matches!(appearance, WindowAppearance::Dark | WindowAppearance::VibrantDark),
        };
        let pick = |light: u32, night: u32| -> Hsla { rgb(if dark { night } else { light }).into() };
        let shadow: Hsla = pick(0x4a3a28, 0x000000);
        Self {
            dark,
            paper: pick(0xf1f3ea, 0x1f1a19),
            side: pick(0xe2e8d8, 0x282120),
            card: pick(0xfffdf8, 0x2c2523),
            line: pick(0xe9e5d8, 0x3b3230),
            well: pick(0xf1ede2, 0x3a312f),
            well_hover: pick(0xe8e2d3, 0x463b38),
            edge: pick(0xe0d9c8, 0x483d3a),
            raised: pick(0xffffff, 0x574a46),
            ink: pick(0x352b2a, 0xf6eadb),
            soft: pick(0x776a62, 0xb3a295),
            on: rgb(ORANGE).into(),
            on_hover: rgb(0xff9546).into(),
            on_ink: rgb(0x2f1c12).into(),
            off: pick(0xcfc7b6, 0x574b47),
            off_hover: pick(0xc1b8a5, 0x665853),
            whisker: pick(0x3d3232, 0xffecd2),
            shadow: shadow.opacity(if dark { 0.34 } else { 0.10 }),
        }
    }

    /// A tight shadow for contact and a wide one for height.
    pub fn lift(&self, height: f32) -> Vec<BoxShadow> {
        vec![
            BoxShadow::new(px(0.), px(1.), self.shadow).blur_radius(px(2.)),
            BoxShadow::new(px(0.), px(height), self.shadow.opacity(0.7)).blur_radius(px(height * 3.)),
        ]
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

/// The interface font Windows uses for the language. Same list as the
/// installer, but Windows 11 has a newer cut of the Latin one, with a second
/// drawing for titles.
pub fn font(language: i32, title: bool, variable: bool) -> SharedString {
    match language {
        1 => "Microsoft YaHei UI",
        2 => "Microsoft JhengHei UI",
        4 => "Yu Gothic UI",
        5 => "Malgun Gothic",
        _ if variable && title => VARIABLE[1],
        _ if variable => VARIABLE[0],
        _ => "Segoe UI",
    }
    .into()
}

const VARIABLE: [&str; 2] = ["Segoe UI Variable Text", "Segoe UI Variable Display"];

/// Whether both cuts are installed. Windows 10 has neither.
pub fn variable(cx: &App) -> bool {
    let names = cx.text_system().all_font_names();
    VARIABLE.iter().all(|wanted| names.iter().any(|name| name == wanted))
}

/// Digits of one width, so that a changing number stays in place.
pub fn even_digits() -> FontFeatures {
    FontFeatures(Arc::new(vec![("tnum".into(), 1)]))
}

/// The type ramp of Windows 11. Fixed line heights keep rows on whole pixels.
pub trait Ramp: Styled + Sized {
    fn body(self) -> Self {
        self.text_size(px(14.)).line_height(px(20.))
    }
    fn caption(self) -> Self {
        self.text_size(px(12.)).line_height(px(16.))
    }
    fn title(self) -> Self {
        self.text_size(px(20.)).line_height(px(28.))
    }
}

impl<E: Styled> Ramp for E {}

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
        assert_eq!(colorref(Theme::of(1, WindowAppearance::Light).side), 0xd8e8e2);
        assert_eq!(colorref(Theme::of(2, WindowAppearance::Light).side), 0x202128);
    }
}
