//! Line icons on a 24 by 24 sheet. GPUI keeps the shape and tints it.
use gpui::{Hsla, Styled, Svg, px, svg};

macro_rules! icons {
    ($($name:ident $body:literal)*) => {
        $(pub const $name: &str = concat!(
            r#"<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="black" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">"#,
            $body,
            "</svg>"
        );)*
    };
}

icons! {
    DESK r#"<rect x="2.5" y="6" width="19" height="12" rx="3"/><path d="M6.5 10h.01M10.2 10h.01M13.8 10h.01M17.5 10h.01M8.5 14h7"/>"#
    CATS r#"<path d="M4 11.5V5.2c0-.8.9-1.2 1.5-.7l3 2.6a12 12 0 0 1 7 0l3-2.6c.6-.5 1.5-.1 1.5.7v6.3c.3.8.5 1.6.5 2.4 0 3.8-3.800 6.600-8.500 6.600S3.500 17.700 3.500 13.900c0-.8.2-1.600.5-2.400z"/><path d="M8.700 12.500v.8M15.300 12.500v.8M11 16l1 .8 1-.8"/>"#
    HAND r#"<path d="M7.500 12.500V6.300a1.500 1.500 0 0 1 3 0V11m0-1V4.500a1.500 1.500 0 0 1 3 0V11m0-4.700a1.500 1.500 0 0 1 3 0V12m0-2.700a1.500 1.500 0 0 1 3 0V15c0 3.600-2.600 6-6.200 6-2.700 0-4.300-1-5.700-3.200l-3-4.700c-.9-1.600 1-3 2.300-1.700l1.600 1.800"/>"#
    SOUND r#"<path d="M11 5 6.800 8.500H4a1 1 0 0 0-1 1v5a1 1 0 0 0 1 1h2.800L11 19z"/><path d="M15 9.200a4 4 0 0 1 0 5.600M17.800 6.500a8 8 0 0 1 0 11"/>"#
    MUTED r#"<path d="M11 5 6.800 8.500H4a1 1 0 0 0-1 1v5a1 1 0 0 0 1 1h2.800L11 19z"/><path d="m15.500 9.500 5 5m0-5-5 5"/>"#
    DISPLAY r#"<rect x="2.500" y="4" width="19" height="13" rx="2.500"/><path d="M12 17v3.500M8 20.500h8"/>"#
    GENERAL r#"<path d="M4 7h9M19 7h1M4 17h1M11 17h9"/><circle cx="16" cy="7" r="2.700"/><circle cx="8" cy="17" r="2.700"/>"#
    CAMERA r#"<rect x="2.500" y="6.500" width="13" height="11" rx="2.500"/><path d="m15.500 11 6-3.200v8.400l-6-3.200"/>"#
    COME r#"<path d="M12 4v11M7.500 10.800 12 15.300l4.500-4.500M5 20h14"/>"#
    BACK r#"<path d="M8.500 5 4 9.500 8.500 14"/><path d="M4 9.500h10a5.500 5.500 0 0 1 0 11h-3"/>"#
    PLAY r#"<path d="M8 5.500v13l10.500-6.500z"/>"#
    UP r#"<path d="M12 19V5M6 11l6-6 6 6"/>"#
    DOWN r#"<path d="M12 5v14M6 13l6 6 6-6"/>"#
    PLUS r#"<path d="M12 5v14M5 12h14"/>"#
    SWAP r#"<path d="M4 8.500h15M15 4.500l4 4-4 4M20 15.500H5M9 11.500l-4 4 4 4"/>"#
    TARGET r#"<circle cx="12" cy="12" r="6.500"/><path d="M12 2.500v4M12 17.500v4M2.500 12h4M17.500 12h4"/>"#
    TIMER r#"<path d="M3 12h4l3-7.500 4 15 3-7.500h4"/>"#
    REPORT r#"<path d="M5 20v-7M12 20V4M19 20V9.500"/>"#
    POWER r#"<path d="M12 3.500V12M7 6.800a7.500 7.500 0 1 0 10 0"/>"#
    OPENER r#"<path d="m8 9.500 4-4 4 4M8 14.500l4 4 4-4"/>"#
    CHECK r#"<path d="m5 12.500 4.500 4.500L19 7.500"/>"#
}

pub fn icon(shape: &'static str, size: f32, colour: Hsla) -> Svg {
    svg().data(shape.as_bytes()).flex_none().size(px(size)).text_color(colour)
}
