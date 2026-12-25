//! Controls shaped like the things on the desk: key caps and white paws.
use crate::{cat, host::send, theme::Theme};
use gpui::{
    AnyElement, Div, ElementId, Hsla, Role, SharedString, Stateful, Toggled, div,
    prelude::*, px, rgb,
};

/// Shown while the keyboard moves the focus. A shadow would need spare room,
/// so every control carries a clear border of the same width.
fn focus<E: InteractiveElement>(element: E, t: &Theme) -> E {
    let ring = t.ink;
    element.focus_visible(move |s| s.border_color(ring))
}

/// A key cap. A chosen one is the orange Esc key, held down.
pub fn key(id: impl Into<ElementId>, label: impl Into<SharedString>, on: bool, t: &Theme) -> Stateful<Div> {
    let label = label.into();
    let (face, hover, edge, ink) = if on {
        (t.on, t.on_hover, t.on_edge, t.on_ink)
    } else {
        (t.key, t.key_hover, t.key_edge, t.ink)
    };
    let cap = div()
        .id(id)
        .role(Role::Button)
        .aria_label(label.clone())
        .tab_index(0)
        .cursor_pointer()
        .rounded(px(9.))
        .border_2()
        .border_color(gpui::transparent_black())
        .group("key")
        .child(
            div()
                .px(px(13.))
                .py(px(5.))
                .flex()
                .items_center()
                .justify_center()
                .rounded(px(7.))
                .bg(face)
                .border_color(edge)
                .map(|s| if on { s.mt(px(2.)).min_h(px(31.)).border_b_1() } else { s.min_h(px(33.)).border_b(px(3.)) })
                .text_color(ink)
                .group_hover("key", move |s| s.bg(hover))
                .child(label),
        );
    focus(cap, t)
}

pub fn act(id: &'static str, label: impl Into<SharedString>, request: impl Into<String>, t: &Theme) -> Stateful<Div> {
    let request = request.into();
    key(id, label, false, t).on_click(move |_, _, _| send(&request))
}

/// One of a few. Asks for `key index` when another one is chosen.
pub fn choice(name: &'static str, labels: Vec<SharedString>, chosen: i32, t: &Theme) -> Div {
    pick(name, labels.into_iter().enumerate().map(|(i, l)| (l, i as i32)).collect(), chosen, t)
}

pub fn pick(name: &'static str, options: Vec<(SharedString, i32)>, chosen: i32, t: &Theme) -> Div {
    div().flex().flex_wrap().gap(px(2.)).children(options.into_iter().map(|(label, value)| {
        let on = value == chosen;
        key((name, value as usize), label, on, t)
            .role(Role::RadioButton)
            .aria_toggled(if on { Toggled::True } else { Toggled::False })
            .on_click(move |_, _, _| send(format!("{name} {value}")))
    }))
}

/// A switch with a paw for a knob. `request` gets 0 or 1 appended.
pub fn switch(request: impl Into<String>, label: impl Into<SharedString>, on: bool, enabled: bool, t: &Theme) -> Stateful<Div> {
    let request = request.into();
    let label = label.into();
    let knob = cat::paw(rgb(0xfff6e8).into(), rgb(0xb59d86).into(), 18.);
    let track = div()
        .flex_none()
        .w(px(42.))
        .h(px(24.))
        .p(px(3.))
        .flex()
        .rounded_full()
        .bg(if on { t.on } else { t.off })
        .when(on, |s| s.justify_end())
        .child(knob);
    let row = div()
        .id(SharedString::from(request.clone()))
        .role(Role::Switch)
        .aria_label(label.clone())
        .aria_toggled(if on { Toggled::True } else { Toggled::False })
        .w_full()
        .min_h(px(48.))
        .px(px(14.))
        .py(px(8.))
        .flex()
        .items_center()
        .justify_between()
        .gap(px(16.))
        .rounded(px(12.))
        .border_2()
        .border_color(gpui::transparent_black())
        .child(div().flex_1().min_w_0().child(label))
        .child(track);
    if !enabled {
        return row.opacity(0.45);
    }
    focus(row, t)
        .tab_index(0)
        .cursor_pointer()
        .on_click(move |_, _, _| send(format!("{request} {}", u8::from(!on))))
}

/// A label with its control. The control drops below when there is no room.
pub fn row(label: impl Into<SharedString>, control: impl IntoElement) -> Div {
    div()
        .w_full()
        .min_h(px(48.))
        .px(px(16.))
        .py(px(8.))
        .flex()
        .flex_wrap()
        .items_center()
        .justify_between()
        .gap_x(px(16.))
        .gap_y(px(6.))
        .child(div().child(label.into()))
        .child(div().max_w_full().child(control))
}

pub fn card(rows: Vec<AnyElement>, t: &Theme) -> Div {
    let line = t.line;
    div().w_full().rounded(px(14.)).bg(t.card).children(rows.into_iter().enumerate().map(
        move |(i, row)| {
            div()
                .w_full()
                .when(i > 0, |s| s.child(div().mx(px(16.)).h(px(1.)).bg(line)))
                .child(row)
        },
    ))
}

pub fn note(text: impl Into<SharedString>, colour: Hsla) -> Div {
    div().text_size(px(12.)).text_color(colour).child(text.into())
}

/// Lets a page with a long list of rows read as plain statements.
pub fn list(rows: impl IntoIterator<Item = Option<AnyElement>>) -> Vec<AnyElement> {
    rows.into_iter().flatten().collect()
}
