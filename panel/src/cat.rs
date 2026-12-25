//! Cat faces drawn from the breed colours the host sends. No image files.
use crate::{
    host::Coat,
    theme::{MILK, Theme},
};
use gpui::{
    AnyElement, Bounds, Hsla, IntoElement, PathBuilder, Pixels, Point, Styled, Window, canvas,
    hsla, point, px, rgb,
};
use std::f32::consts::{PI, TAU};

type Dot = (f32, f32);

/// Draws on a 100 by 92 sheet, scaled to fit the bounds.
struct Pen<'a> {
    window: &'a mut Window,
    origin: Point<Pixels>,
    unit: f32,
}

impl Pen<'_> {
    fn at(&self, p: Dot) -> Point<Pixels> {
        self.origin + point(px(p.0 * self.unit), px(p.1 * self.unit))
    }
    fn fill(&mut self, dots: &[Dot], colour: Hsla) {
        self.draw(PathBuilder::fill(), dots, true, colour);
    }
    fn stroke(&mut self, dots: &[Dot], width: f32, colour: Hsla) {
        let width = px((width * self.unit).max(0.8));
        self.draw(PathBuilder::stroke(width), dots, false, colour);
    }
    fn draw(&mut self, mut path: PathBuilder, dots: &[Dot], close: bool, colour: Hsla) {
        let Some((first, rest)) = dots.split_first() else { return };
        path.move_to(self.at(*first));
        for dot in rest {
            path.line_to(self.at(*dot));
        }
        if close {
            path.close();
        }
        if let Ok(path) = path.build() {
            self.window.paint_path(path, colour);
        }
    }
    fn oval(&mut self, c: Dot, rx: f32, ry: f32, colour: Hsla) {
        self.fill(&oval(c, rx, ry), colour);
    }
}

fn oval(c: Dot, rx: f32, ry: f32) -> Vec<Dot> {
    (0..48)
        .map(|i| {
            let a = i as f32 / 48. * TAU;
            (c.0 + rx * a.cos(), c.1 + ry * a.sin())
        })
        .collect()
}

/// A quadratic curve.
fn curve(a: Dot, bend: Dot, b: Dot) -> impl Iterator<Item = Dot> {
    (0..=12).map(move |i| {
        let t = i as f32 / 12.;
        let (p, q, r) = ((1. - t) * (1. - t), 2. * t * (1. - t), t * t);
        (p * a.0 + q * bend.0 + r * b.0, p * a.1 + q * bend.1 + r * b.1)
    })
}

/// A pointed stripe, widest in the middle.
fn stripe(a: Dot, b: Dot, width: f32) -> Vec<Dot> {
    let (dx, dy) = (b.0 - a.0, b.1 - a.1);
    let length = dx.hypot(dy).max(0.01);
    let (nx, ny) = (-dy / length * width, dx / length * width);
    let middle = ((a.0 + b.0) / 2., (a.1 + b.1) / 2.);
    curve(a, (middle.0 + nx, middle.1 + ny), b)
        .chain(curve(b, (middle.0 - nx, middle.1 - ny), a))
        .collect()
}

fn mirror(dots: &[Dot]) -> Vec<Dot> {
    dots.iter().map(|d| (100. - d.0, d.1)).collect()
}

fn dim(colour: u32, by: f32) -> Hsla {
    // Channel by channel. Lowering the lightness turns cream into orange.
    let part = |shift: u32| (((colour >> shift & 255) as f32 * by) as u32) << shift;
    rgb(part(16) | part(8) | part(0)).into()
}

const CENTRE: Dot = (50., 53.);

/// The outline of the head at an angle, clockwise from the right.
fn rim(coat: &Coat, a: f32, inset: f32) -> Dot {
    let low = a.sin().max(0.);
    let rx = 38. + low * (3. + coat.cheek as f32 * 0.35) - inset;
    (CENTRE.0 + rx * a.cos(), CENTRE.1 + (32. - inset) * a.sin())
}

fn ear(coat: &Coat, inset: f32) -> Vec<Dot> {
    let tall = 1. + coat.ear as f32 / 100.;
    let tip = (17. + inset * 0.9, 34. - (32. - inset * 2.4) * tall);
    let (outer, inner) = ((12.5 + inset, 45.), (45. - inset * 1.7, 27.));
    curve(outer, (11.5 + inset, 24.), (tip.0 - 1.6, tip.1 + 2.))
        .chain(curve((tip.0 - 1.6, tip.1 + 2.), (tip.0 + 0.6, tip.1 - 1.4), (tip.0 + 3.2, tip.1 + 1.)))
        .chain(curve((tip.0 + 3.2, tip.1 + 1.), (34. - inset, 15. + inset), inner))
        .collect()
}

fn head(pen: &mut Pen, coat: &Coat, gaze: Dot, open: f32, t: &Theme) {
    let base: Hsla = rgb(coat.base).into();
    let mark: Hsla = rgb(coat.mark).into();
    let patch: Hsla = rgb(coat.patch).into();
    let milk: Hsla = rgb(MILK).into();
    let edge = dim(coat.base, 0.68);
    // Coat patterns, in the order of npr::Pattern.
    let (tabby, patched, spots, points) =
        (coat.pattern == 1, coat.pattern == 2, coat.pattern == 3, coat.pattern == 4);

    let ears = match () {
        _ if points => (mark, mark),
        _ if patched => (patch, mark),
        _ => (base, base),
    };
    let (outer, inner) = (ear(coat, 0.), ear(coat, 5.));
    let pink: Hsla = rgb(0xc46f68).into();
    for (dots, inside, fur) in
        [(outer.clone(), inner.clone(), ears.0), (mirror(&outer), mirror(&inner), ears.1)]
    {
        pen.fill(&dots, fur);
        pen.stroke(&dots, 0.9, edge);
        pen.fill(&inside, pink);
    }

    let outline: Vec<Dot> = (0..=72).map(|i| rim(coat, i as f32 / 72. * TAU, 0.)).collect();
    pen.fill(&outline, base);

    if patched {
        // Both follow the outline of the head, then cut back across the brow.
        let shape = |from: f32, to: f32, bend: Dot| -> Vec<Dot> {
            let edge: Vec<Dot> =
                (0..=20).map(|i| rim(coat, from + (to - from) * i as f32 / 20., 0.)).collect();
            let (a, b) = (edge[20], edge[0]);
            edge.into_iter().chain(curve(a, bend, b)).collect()
        };
        pen.fill(&shape(PI * 0.94, PI * 1.45, (45., 50.)), patch);
        pen.fill(&shape(PI * 1.60, PI * 1.93, (62., 42.)), mark);
    }
    if points {
        // Three soft layers stand in for the blurred edge of the mask.
        let wide = if coat.muzzle == 2 { 9. } else { 0. };
        for (grow, alpha) in [(6., 0.22), (3., 0.4), (0., 1.)] {
            pen.oval((50., 59.), 19. + wide + grow, 17. + grow, mark.opacity(alpha));
        }
    }
    if tabby || spots {
        for (a, b) in [((50., 22.5), (50., 36.)), ((41., 24.), (43.5, 35.)), ((59., 24.), (56.5, 35.))] {
            pen.fill(&stripe(a, b, 2.6), mark);
        }
        for (a, b) in [((11.5, 57.), (21., 59.)), ((14., 66.), (23., 65.))] {
            let dots = stripe(a, b, 2.2);
            pen.fill(&dots, mark);
            pen.fill(&mirror(&dots), mark);
        }
    }
    if spots {
        for dot in [(32., 31.5), (24., 38.5), (27., 74.), (35., 78.5)] {
            pen.oval(dot, 2.6, 2., mark);
            pen.oval((100. - dot.0, dot.1), 2.6, 2., mark);
            pen.oval(dot, 1.1, 0.8, patch);
            pen.oval((100. - dot.0, dot.1), 1.1, 0.8, patch);
        }
    }
    match coat.muzzle {
        // The tuxedo's is lopsided on purpose.
        1 => {
            pen.oval((45.5, 72.), 9.5, 7.6, milk);
            pen.oval((55., 72.5), 7.5, 6.6, milk);
            pen.fill(&curve((44., 69.), (49., 60.), (50.5, 60.)).chain(curve((50.5, 60.), (53., 63.), (58., 69.))).collect::<Vec<_>>(), milk);
        }
        2 => {
            pen.oval((43.5, 72.), 10.5, 8.2, milk);
            pen.oval((56.5, 72.), 10.5, 8.2, milk);
            let blaze: Vec<Dot> = curve((50., 27.), (48.5, 55.), (38., 69.))
                .chain(curve((62., 69.), (51.5, 55.), (50., 27.)))
                .collect();
            pen.fill(&blaze, milk);
        }
        3 => {
            pen.oval((44., 72.), 9.5, 7.4, milk.opacity(0.6));
            pen.oval((56., 72.), 9.5, 7.4, milk.opacity(0.6));
        }
        _ => {}
    }
    pen.stroke(&outline, 0.9, edge);

    let night: Hsla = rgb(0x2a1f1f).into();
    for (x, colour) in [(31.5, coat.left), (68.5, coat.right)] {
        if open < 0.3 {
            let lid: Vec<Dot> = curve((x - 9., 53.), (x, 59.), (x + 9., 53.)).collect();
            let line = if base.l < 0.45 || points { milk.opacity(0.75) } else { night };
            pen.stroke(&lid, 1.8, line);
            continue;
        }
        pen.oval((x, 53.), 11.6, 11.8, night);
        pen.oval((x, 53.3), 10.6, 10.8, rgb(colour).into());
        let pupil = (x + gaze.0 * 4.6, 53.3 + gaze.1 * 3.4);
        pen.oval(pupil, 4.9, 6.9, night);
        pen.oval((pupil.0 + 1.6, pupil.1 - 3.1), 1.6, 1.8, hsla(0.11, 1., 0.97, 1.));
    }

    let nose: Hsla = if coat.dark_nose { rgb(0x2f2424).into() } else { rgb(0xd9807a).into() };
    let tip: Vec<Dot> = curve((46.6, 64.4), (50., 62.8), (53.4, 64.4))
        .chain(curve((53.4, 64.4), (52.2, 67.8), (50., 68.2)))
        .chain(curve((50., 68.2), (47.8, 67.8), (46.6, 64.4)))
        .collect();
    pen.fill(&tip, nose);
    let dark = base.l < 0.35 && coat.muzzle == 0 || points && coat.muzzle == 0;
    let mouth = if dark { milk.opacity(0.55) } else { night.opacity(0.85) };
    let left: Vec<Dot> = curve((50., 68.2), (49.5, 73.), (44.8, 72.4)).collect();
    pen.stroke(&left, 1., mouth);
    pen.stroke(&mirror(&left), 1., mouth);
    for (a, bend, b) in [((21., 66.), (10., 63.), (1.5, 64.5)), ((21.5, 70.), (12., 70.), (4., 74.5))] {
        let hair: Vec<Dot> = curve(a, bend, b).collect();
        pen.stroke(&hair, 0.7, t.whisker.opacity(0.6));
        pen.stroke(&mirror(&hair), 0.7, t.whisker.opacity(0.6));
    }
}

/// Every face watches the pointer, and looks ahead once it leaves the window.
fn gaze(centre: Point<Pixels>, window: &Window) -> Dot {
    let mouse = window.mouse_position();
    let size = window.viewport_size();
    if mouse.x < px(0.) || mouse.y < px(0.) || mouse.x > size.width || mouse.y > size.height {
        return (0., 0.);
    }
    let (dx, dy) = (f32::from(mouse.x - centre.x) / 160., f32::from(mouse.y - centre.y) / 160.);
    let reach = dx.hypot(dy).max(1.);
    (dx / reach, dy / reach)
}

fn pen<'a>(bounds: Bounds<Pixels>, window: &'a mut Window) -> Pen<'a> {
    Pen { origin: bounds.origin, unit: f32::from(bounds.size.width) / 100., window }
}

/// A head, `width` wide.
pub fn face(coat: Coat, width: f32, awake: bool, t: Theme) -> AnyElement {
    canvas(
        |_, _, _| {},
        move |bounds, _, window, _| {
            let look = gaze(bounds.center(), window);
            head(&mut pen(bounds, window), &coat, look, if awake { 1. } else { 0. }, &t);
        },
    )
    .w(px(width))
    .h(px(width * 0.88))
    .into_any_element()
}

/// Shoulders for the cat that leans over the rim. The parent clips them.
pub fn shoulders(coat: Coat, width: f32) -> AnyElement {
    canvas(
        |_, _, _| {},
        move |bounds, _, window, _| {
            let mut pen = pen(bounds, window);
            pen.oval((50., 62.), 46., 52., rgb(coat.base).into());
            pen.stroke(&oval((50., 62.), 46., 52.), 0.8, dim(coat.base, 0.68));
            if coat.sock {
                pen.oval((50., 22.), 21., 34., rgb(MILK).into());
            }
        },
    )
    .w(px(width))
    .h(px(width * 0.5))
    .into_any_element()
}

/// One paw, seen from the front.
pub fn paw(colour: Hsla, line: Hsla, size: f32) -> AnyElement {
    canvas(
        |_, _, _| {},
        move |bounds, _, window, _| {
            let mut pen = pen(bounds, window);
            pen.oval((50., 50.), 49., 49., colour);
            for x in [35., 65.] {
                pen.stroke(&[(x, 62.), (x, 90.)], 6., line);
            }
        },
    )
    .size(px(size))
    .into_any_element()
}

/// The colour of a cat's front paws.
pub fn paws(coat: &Coat) -> (Hsla, Hsla) {
    let colour = if coat.sock {
        MILK
    } else if coat.pattern == 4 {
        coat.mark
    } else {
        coat.base
    };
    let light = Hsla::from(rgb(colour)).l > 0.4;
    (rgb(colour).into(), if light { rgb(0x9c7f6c).into() } else { Hsla::from(rgb(MILK)).opacity(0.5) })
}
