//! Quiet controls. Orange is kept for what is on, and every knob is a paw.
use crate::{
    Panel, cat,
    host::send,
    icons::{CHECK, MUTED, OPENER, SOUND, icon},
    theme::{Ramp, Theme, even_digits},
};
use gpui::{
    Anchor, AnimationExt, AnyElement, Bounds, Context, Div, DragMoveEvent, ElementId, Empty, Hsla, MouseButton, Pixels,
    Role, SharedString, SpringAnimation, SpringConfig, Stateful, Toggled, anchored, canvas, deferred, div, prelude::*,
    px, rgb,
};
use std::{cell::Cell, rc::Rc};

/// Slightly springy, settled within a quarter of a second.
const GLIDE: SpringConfig = SpringConfig::new(700., 42., 1.);

/// Shown while the keyboard moves the focus. Every control carries a clear
/// border of the same width, so nothing moves.
fn focus<E: InteractiveElement + Styled>(element: E, t: &Theme) -> E {
    let ring = t.ink;
    element.border_2().border_color(gpui::transparent_black()).focus_visible(move |s| s.border_color(ring))
}

/// A push button. A strong one is the single most important on its page.
pub fn button(id: impl Into<ElementId>, shape: Option<&'static str>, label: impl Into<SharedString>, strong: bool, t: &Theme) -> Stateful<Div> {
    let label = label.into();
    let (face, hover, ink, mark) =
        if strong { (t.on, t.on_hover, t.on_ink, t.on_ink) } else { (t.well, t.well_hover, t.ink, t.soft) };
    let cap = div().id(id).role(Role::Button).aria_label(label.clone()).tab_index(0).cursor_pointer().rounded(px(11.)).group("button").child(
        div()
            .h(px(32.))
            .px(px(12.))
            .flex()
            .items_center()
            .justify_center()
            .gap(px(7.))
            .rounded(px(9.))
            .bg(face)
            .border_1()
            .border_color(if strong { t.on } else { t.edge })
            .text_color(ink)
            .whitespace_nowrap()
            .group_hover("button", move |s| s.bg(hover))
            .children(shape.map(|shape| icon(shape, 15., mark)))
            .child(label),
    );
    focus(cap, t)
}

pub fn act(id: &'static str, shape: &'static str, label: impl Into<SharedString>, request: impl Into<String>, t: &Theme) -> Stateful<Div> {
    let request = request.into();
    button(id, Some(shape), label, false, t).on_click(move |_, _, _| send(&request))
}

/// A line of buttons that starts where the labels of a card start.
pub fn buttons() -> Div {
    div().px(px(14.)).py(px(8.)).flex().flex_wrap().gap(px(4.))
}

fn knob(on: bool, size: f32) -> Div {
    let mark = if on { rgb(0xe0762a) } else { rgb(0xb9aa98) };
    div()
        .size(px(size))
        .flex()
        .items_center()
        .justify_center()
        .rounded_full()
        .bg(rgb(0xfffaf1))
        .shadow(vec![gpui::BoxShadow::new(px(0.), px(1.), gpui::black().opacity(0.22)).blur_radius(px(3.))])
        .child(cat::pads(mark.into(), size * 0.62))
}

/// `request` gets 0 or 1 appended.
pub fn switch(request: impl Into<String>, label: impl Into<SharedString>, on: bool, enabled: bool, t: &Theme) -> Stateful<Div> {
    let request = request.into();
    let label = label.into();
    let hover = if on { t.on_hover } else { t.off_hover };
    let track = div()
        .relative()
        .flex_none()
        .w(px(44.))
        .h(px(26.))
        .rounded_full()
        .bg(if on { t.on } else { t.off })
        .when(enabled, |s| s.group_hover("switch", move |s| s.bg(hover)))
        .child(
            div().absolute().top(px(3.)).child(knob(on, 20.)).with_spring(
                "knob",
                SpringAnimation::new(GLIDE).to(if on { 21f32 } else { 3. }),
                |s, x| s.left(px(x)),
            ),
        );
    let row = div()
        .id(SharedString::from(request.clone()))
        .role(Role::Switch)
        .aria_label(label.clone())
        .aria_toggled(if on { Toggled::True } else { Toggled::False })
        .group("switch")
        .w_full()
        .min_h(px(50.))
        .px(px(14.))
        .py(px(8.))
        .flex()
        .items_center()
        .justify_between()
        .gap(px(16.))
        .rounded(px(14.));
    let row = focus(row, t).child(div().flex_1().min_w_0().child(label)).child(track);
    if !enabled {
        return row.opacity(0.45);
    }
    row.tab_index(0).cursor_pointer().on_click(move |_, _, _| send(format!("{request} {}", u8::from(!on))))
}

/// A label with its control. The control drops below when there is no room.
pub fn row(label: impl IntoElement, control: impl IntoElement) -> Div {
    div()
        .w_full()
        .min_h(px(50.))
        .pl(px(16.))
        .pr(px(14.))
        .py(px(7.))
        .flex()
        .flex_wrap()
        .items_center()
        .justify_between()
        .gap_x(px(16.))
        .gap_y(px(6.))
        .child(div().child(label))
        .child(div().max_w_full().child(control))
}

pub fn card(rows: Vec<AnyElement>, t: &Theme) -> Div {
    let line = t.line;
    sheet(t).children(rows.into_iter().enumerate().map(move |(i, row)| {
        div().w_full().when(i > 0, |s| s.child(div().mx(px(16.)).h(px(1.)).bg(line))).child(row)
    }))
}

/// The empty surface of a card.
pub fn sheet(t: &Theme) -> Div {
    div().w_full().rounded(px(16.)).bg(t.card).border_1().border_color(t.line).shadow(t.lift(3.))
}

pub fn note(text: impl Into<SharedString>, colour: Hsla) -> Div {
    div().caption().text_color(colour).child(text.into())
}

/// Lets a page with a long list of rows read as plain statements.
pub fn list(rows: impl IntoIterator<Item = Option<AnyElement>>) -> Vec<AnyElement> {
    rows.into_iter().flatten().collect()
}

/// A rough width, enough to tell a short set of options from a long one.
fn width(options: &[(SharedString, i32)]) -> f32 {
    let letters = options.iter().flat_map(|(label, _)| label.chars());
    letters.map(|c| if c >= '\u{1100}' { 14. } else { 7.4 }).sum::<f32>() + options.len() as f32 * 28.
}

impl Panel {
    /// One of a few. Asks for `name value` when another one is chosen. Side by
    /// side when they fit, and in a list otherwise.
    pub fn pick(&self, name: &'static str, options: Vec<(SharedString, i32)>, chosen: i32) -> AnyElement {
        if options.len() > 5 || width(&options) > 410. {
            return self.menu(name, options, chosen);
        }
        let t = &self.theme;
        div()
            .p(px(2.))
            .flex()
            .rounded(px(11.))
            .bg(t.well)
            .children(options.into_iter().map(|(label, value)| {
                let on = value == chosen;
                let ink = t.ink;
                let segment = div()
                    .id((name, value as usize))
                    .role(Role::RadioButton)
                    .aria_label(label.clone())
                    .aria_toggled(if on { Toggled::True } else { Toggled::False })
                    .tab_index(0)
                    .cursor_pointer()
                    .h(px(30.))
                    .px(px(12.))
                    .flex()
                    .items_center()
                    .rounded(px(9.))
                    .whitespace_nowrap()
                    .text_color(if on { t.ink } else { t.soft })
                    .when(on, |s| s.bg(t.raised).shadow(t.lift(1.)))
                    .when(!on, |s| s.hover(move |s| s.text_color(ink)));
                focus(segment, t).child(label).on_click(move |_, _, _| send(format!("{name} {value}")))
            }))
            .into_any_element()
    }

    fn menu(&self, name: &'static str, options: Vec<(SharedString, i32)>, chosen: i32) -> AnyElement {
        let t = &self.theme;
        let open = self.open == Some(name);
        let at = options.iter().position(|(_, value)| *value == chosen);
        let label = at.map(|i| options[i].0.clone()).unwrap_or_default();
        let near = |step: isize| at.and_then(|i| options.get(i.checked_add_signed(step)?)).map(|(_, value)| *value);
        let (before, after) = (near(-1), near(1));
        let me = self.me.clone();
        let hover = t.well_hover;
        let trigger = div()
            .id(name)
            .role(Role::ComboBox)
            .aria_label(label.clone())
            .aria_expanded(open)
            .tab_index(0)
            .cursor_pointer()
            .rounded(px(11.))
            .group("menu")
            .on_click(move |_, _, cx| {
                let _ = me.update(cx, |panel, cx| panel.unfold((!open).then_some(name), cx));
            })
            // The arrows change the value whether or not the list is open.
            .on_key_down(move |event, _, cx| {
                let value = match event.keystroke.key.as_str() {
                    "up" => before,
                    "down" => after,
                    _ => return,
                };
                cx.stop_propagation();
                if let Some(value) = value {
                    send(format!("{name} {value}"));
                }
            });
        let face = div()
            .h(px(32.))
            .pl(px(12.))
            .pr(px(8.))
            .flex()
            .items_center()
            .gap(px(8.))
            .rounded(px(9.))
            .bg(if open { t.well_hover } else { t.well })
            .group_hover("menu", move |s| s.bg(hover))
            .whitespace_nowrap()
            .child(div().when(name == "device", |s| s.max_w(px(350.)).truncate()).child(label))
            .child(icon(OPENER, 14., t.soft));
        focus(trigger, t)
            .relative()
            .child(face)
            .when(open, |s| {
                let rows = options.into_iter().map(|(label, value)| self.item(name, label, value, value == chosen));
                let sheet = div()
                    .id("list")
                    .when(name == "device", |s| s.max_h(px(300.)).overflow_y_scroll())
                    .occlude()
                    .min_w(px(180.))
                    .p(px(5.))
                    .rounded(px(13.))
                    .bg(t.card)
                    .border_1()
                    .border_color(t.line)
                    .shadow(t.lift(10.))
                    .children(rows);
                s.child(div().absolute().right_0().top(px(36.)).child(deferred(
                    anchored().anchor(Anchor::TopRight).snap_to_window_with_margin(px(10.)).child(sheet),
                )))
            })
            .into_any_element()
    }

    fn item(&self, name: &'static str, label: SharedString, value: i32, on: bool) -> Stateful<Div> {
        let t = &self.theme;
        let me = self.me.clone();
        let hover = t.well;
        div()
            .id((name, value as usize))
            .role(Role::ListBoxOption)
            .aria_label(label.clone())
            .aria_selected(on)
            .cursor_pointer()
            .h(px(32.))
            .px(px(10.))
            .flex()
            .items_center()
            .justify_between()
            .gap(px(20.))
            .rounded(px(8.))
            .whitespace_nowrap()
            .hover(move |s| s.bg(hover))
            .child(div().when(name == "device", |s| s.max_w(px(390.)).truncate()).child(label))
            .children(on.then(|| icon(CHECK, 15., t.on)))
            .on_click(move |_, _, cx| {
                cx.stop_propagation();
                send(format!("{name} {value}"));
                let _ = me.update(cx, |panel, cx| panel.unfold(None, cx));
            })
    }

    pub fn unfold(&mut self, name: Option<&'static str>, cx: &mut Context<Self>) {
        self.open = name;
        cx.notify();
    }

    /// Five steps from silent to full.
    pub fn volume(&self, name: &'static str, level: i32) -> AnyElement {
        let t = &self.theme;
        let label = if level > 0 { SharedString::from(format!("{}%", level * 25)) } else { self.t("Mute") };
        let title = self.t(if name == "key.volume" { "KeyVolume" } else if name == "mouse.volume" { "MouseVolume" } else { "CatVolume" });
        div()
            .flex()
            .items_center()
            .gap(px(6.))
            .child(icon(if level > 0 { SOUND } else { MUTED }, 17., t.soft))
            .child(self.slider(name, title, label, Stops { least: 0, step: 1, count: 5, gap: 36. }, level))
            .into_any_element()
    }

    /// The size of the cat in percent, the same steps as `src/screens.hpp` · CatScale.
    pub fn scale(&self, percent: i32) -> AnyElement {
        let stops = Stops { least: 40, step: 10, count: 17, gap: 12. };
        self.slider("scale", self.t("SizeLabel"), format!("{percent}%").into(), stops, percent)
    }

    /// Asks for `name value` for each stop the knob is dragged to.
    fn slider(&self, name: &'static str, title: SharedString, label: SharedString, stops: Stops, value: i32) -> AnyElement {
        let t = &self.theme;
        let Stops { count, gap, .. } = stops;
        let at = stops.index(value);
        let ask = move |i: i32| {
            if i != at && (0..count).contains(&i) {
                send(format!("{name} {}", stops.value(i)));
            }
        };
        let wide = gap * (count - 1) as f32;
        // The knob needs its own radius at both ends.
        let edge = (gap / 2.).max(11.);
        let dot = |i: i32| {
            div().absolute().top(px(14.)).left(px(edge + gap * i as f32 - 2.)).size(px(4.)).rounded_full().bg(t.off)
        };
        let glide = |id: &'static str| (id, SpringAnimation::new(GLIDE).to(at as f32 * gap));
        let (fill, slide) = (glide("fill"), glide("slide"));
        let near = move |x: Pixels, bounds: Bounds<Pixels>| stops.nearest(f32::from(x - bounds.left()) - edge);
        let bounds = Rc::new(Cell::new(Bounds::default()));
        let (seen, here) = (bounds.clone(), bounds.clone());
        let on = value > 0;
        let rail = div()
            .id("rail")
            .relative()
            .w(px(wide + edge * 2.))
            .h(px(32.))
            .child(canvas(move |bounds, _, _| seen.set(bounds), |_, _, _, _| {}).absolute().size_full())
            .child(div().absolute().left(px(edge)).top(px(14.)).w(px(wide)).h(px(4.)).rounded_full().bg(t.well_hover))
            // Closer stops would run into a line of their own.
            .when(gap >= 24., |s| s.children((0..count).map(dot)))
            .child(
                div().absolute().left(px(edge)).top(px(14.)).h(px(4.)).rounded_full().bg(t.on)
                    .with_spring(fill.0, fill.1, |s, x| s.w(px(x.max(0.)))),
            )
            .child(
                div().absolute().top(px(5.)).child(knob(on, 22.))
                    .with_spring(slide.0, slide.1, move |s, x| s.left(px(x + edge - 11.))),
            )
            .on_mouse_down(MouseButton::Left, move |event, _, _| ask(near(event.position.x, bounds.get())))
            // A drag goes on outside the rail, so a quick one still reaches the end.
            .on_drag(Slide(name), move |_, _, window, cx| {
                // The move that starts a drag is not reported as part of it.
                ask(near(window.mouse_position().x, here.get()));
                cx.new(|_| Empty)
            })
            .on_drag_move(move |event: &DragMoveEvent<Slide>, _, cx| {
                if event.drag(cx).0 == name {
                    ask(near(event.event.position.x, event.bounds));
                }
            });
        let slider = div()
            .id(name)
            .role(Role::Slider)
            .aria_label(title)
            .aria_value(label.clone())
            .tab_index(0)
            .cursor_pointer()
            .rounded(px(11.))
            .on_key_down(move |event, _, cx| {
                let step = match event.keystroke.key.as_str() {
                    "left" | "down" => -1,
                    "right" | "up" => 1,
                    _ => return,
                };
                cx.stop_propagation();
                ask(at + step);
            });
        div()
            .flex()
            .items_center()
            .gap(px(6.))
            .child(focus(slider, t).child(rail))
            .child(div().w(px(46.)).text_right().font_features(even_digits()).text_color(t.soft).whitespace_nowrap().child(label))
            .into_any_element()
    }
}

/// The slider that is being dragged.
struct Slide(&'static str);

/// Evenly spaced values, `gap` pixels apart.
#[derive(Clone, Copy)]
struct Stops {
    least: i32,
    step: i32,
    count: i32,
    gap: f32,
}

impl Stops {
    fn value(self, i: i32) -> i32 {
        self.least + i * self.step
    }
    fn index(self, value: i32) -> i32 {
        ((value - self.least) / self.step).clamp(0, self.count - 1)
    }
    /// The stop closest to a distance from the first one.
    fn nearest(self, x: f32) -> i32 {
        ((x / self.gap).round() as i32).clamp(0, self.count - 1)
    }
}

#[cfg(test)]
mod tests {
    use super::Stops;

    #[test]
    fn stops() {
        let size = Stops { least: 40, step: 10, count: 17, gap: 12. };
        for i in 0..size.count {
            assert_eq!(size.index(size.value(i)), i);
            assert_eq!(size.nearest(i as f32 * size.gap + 5.), i);
        }
        assert_eq!((size.value(0), size.value(16)), (40, 200));
        // Far outside the rail it stays at the end.
        assert_eq!((size.nearest(-500.), size.nearest(5000.)), (0, 16));
    }
}
