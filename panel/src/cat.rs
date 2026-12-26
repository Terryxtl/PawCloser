//! Cat faces drawn from the breed colours the host sends. No image files.
use crate::{
    host::Coat,
    theme::{MILK, Theme},
};
use gpui::{
    AnyElement, Background, Bounds, Hsla, IntoElement, PathBuilder, Pixels, Point, Styled, Window,
    canvas, linear_color_stop, linear_gradient, point, px, rgb,
};
use std::f32::consts::{PI, TAU};

type Dot = (f32, f32);

/// Draws on a sheet 100 wide, scaled to fit the bounds.
struct Pen<'a> {
    window: &'a mut Window,
    origin: Point<Pixels>,
    unit: f32,
}

impl Pen<'_> {
    fn at(&self, p: Dot) -> Point<Pixels> {
        self.origin + point(px(p.0 * self.unit), px(p.1 * self.unit))
    }
    fn fill(&mut self, dots: &[Dot], colour: impl Into<Background>) {
        self.draw(PathBuilder::fill(), dots, true, colour);
    }
    fn stroke(&mut self, dots: &[Dot], width: f32, colour: impl Into<Background>) {
        let width = px((width * self.unit).max(0.6));
        self.draw(PathBuilder::stroke(width), dots, false, colour);
    }
    fn draw(&mut self, mut path: PathBuilder, dots: &[Dot], close: bool, colour: impl Into<Background>) {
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
    fn oval(&mut self, c: Dot, rx: f32, ry: f32, colour: impl Into<Background>) {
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

/// Channel by channel. Lowering the lightness turns cream into orange.
fn blend_raw(from: u32, to: u32, by: f32) -> u32 {
    let part = |shift: u32| {
        let (a, b) = ((from >> shift & 255) as f32, (to >> shift & 255) as f32);
        ((a + (b - a) * by).round() as u32) << shift
    };
    part(16) | part(8) | part(0)
}

fn blend(from: u32, to: u32, by: f32) -> Hsla {
    rgb(blend_raw(from, to, by)).into()
}

/// Lit from above.
fn shade(colour: u32) -> Background {
    fade(blend(colour, 0xffffff, 0.07), blend(colour, 0x6b3f30, 0.17))
}

/// The same hue, darker and stronger.
fn deep(colour: u32) -> Hsla {
    let part = |shift: u32| (colour >> shift & 255) as f32;
    let top = part(16).max(part(8)).max(part(0)).max(1.);
    let dark = |shift: u32| ((part(shift) * part(shift) / top * 0.86) as u32) << shift;
    rgb(dark(16) | dark(8) | dark(0)).into()
}

fn fade(top: Hsla, bottom: Hsla) -> Background {
    linear_gradient(180., linear_color_stop(top, 0.), linear_color_stop(bottom, 1.))
}

/// The outline of the head at an angle, clockwise from the right: a round
/// skull over a flatter chin.
fn rim(coat: &Coat, a: f32) -> Dot {
    let (x, y) = (a.cos(), a.sin());
    let low = y.max(0.);
    let rx = 38. + low * coat.cheek as f32 * 0.3;
    let square = |v: f32, power: f32| v.abs().powf(power) * v.signum();
    if y < 0. { (50. + rx * square(x, 0.92), 52. + 35.5 * y) } else { (50. + rx * square(x, 0.8), 52. + 26.5 * square(y, 0.9)) }
}

fn ear(coat: &Coat) -> (Vec<Dot>, Vec<Dot>) {
    let tall = 1. + coat.ear as f32 / 100.;
    let at = |x: f32, y: f32| (x, 34. - (34. - y) * tall);
    let outer = curve(at(13., 40.), at(6.5, 20.), at(14., 10.))
        .chain(curve(at(14., 10.), at(18., 4.8), at(23.5, 10.)))
        .chain(curve(at(23.5, 10.), at(30., 15.5), at(36., 25.)))
        .collect();
    let inner = curve(at(15.5, 36.), at(10.5, 21.), at(15.6, 15.4))
        .chain(curve(at(15.6, 15.4), at(18.4, 12.6), at(22.5, 15.6)))
        .chain(curve(at(22.5, 15.6), at(27., 19.), at(30.5, 24.)))
        .collect();
    (outer, inner)
}

/// Part of the head's outline, closed by a wavy edge across the fur.
fn patch(coat: &Coat, from: f32, to: f32, back: &[Dot]) -> Vec<Dot> {
    let mut dots: Vec<Dot> = (0..=24).map(|i| rim(coat, from + (to - from) * i as f32 / 24.)).collect();
    let mut last = dots[24];
    for pair in back.chunks_exact(2) {
        dots.extend(curve(last, pair[0], pair[1]));
        last = pair[1];
    }
    dots
}

fn eye(pen: &mut Pen, x: f32, colour: u32, gaze: Dot) {
    let night: Hsla = rgb(0x241a1a).into();
    let side = if x < 50. { 1. } else { -1. };
    // The upper lid is the heavier line.
    pen.oval((x, 56.6), 12.3, 12.6, night);
    pen.oval((x, 57.1), 11., 11.3, fade(deep(colour), blend(colour, 0xffffff, 0.12)));
    let (px, py) = (x + side * 0.9 + gaze.0 * 2.2, 57.1 + gaze.1 * 1.6);
    pen.oval((px, py), 7.2, 9.2, night);
    pen.oval((px + side * 2.4, py - 4.6), 2.7, 2.7, rgb(0xfffdf0));
    pen.oval((px - side * 3.4, py + 4.6), 1.2, 1.2, rgb(blend_raw(colour, 0xffffff, 0.45)));
}

fn head(pen: &mut Pen, coat: &Coat, gaze: Dot, open: bool, t: &Theme) {
    let milk: Hsla = rgb(MILK).into();
    let night: Hsla = rgb(0x2a1f1f).into();
    // Coat patterns, in the order of npr::Pattern.
    let (tabby, patched, spots, points) =
        (coat.pattern == 1, coat.pattern == 2, coat.pattern == 3, coat.pattern == 4);

    // Dark fur needs a light edge on a dark page.
    let line = |fur: u32| {
        let light = t.dark && Hsla::from(rgb(fur)).l < 0.45;
        if light { blend(fur, MILK, 0.28) } else { blend(fur, 0x2a1512, 0.33) }
    };
    let ears = match () {
        _ if points => (coat.mark, coat.mark),
        _ if patched => (coat.patch, coat.mark),
        _ => (coat.base, coat.base),
    };
    let (outer, inner) = ear(coat);
    for (dots, inside, fur) in [(outer.clone(), inner.clone(), ears.0), (mirror(&outer), mirror(&inner), ears.1)] {
        pen.stroke(&dots, 1., line(fur));
        pen.fill(&dots, shade(fur));
        // The fur of a dark ear shows through at the tip.
        pen.fill(&inside, fade(blend(fur, 0xeeb0a2, 0.72), blend(fur, 0xc4655c, 0.88)));
    }

    let outline: Vec<Dot> = (0..=96).map(|i| rim(coat, i as f32 / 96. * TAU)).collect();
    pen.stroke(&outline, 1., line(coat.base));
    pen.fill(&outline, shade(coat.base));

    if patched {
        let left = [(37., 21.), (38., 26.), (42., 29.), (35., 32.), (35., 37.), (29., 37.5), (29., 42.5), (22., 43.), (20., 47.), (17., 45.)];
        pen.fill(&patch(coat, PI * 1.03, PI * 1.42, &left), shade(coat.patch));
        let right = [(82., 37.), (77., 36.), (75., 30.), (69., 28.), (67., 22.), (62., 20.)];
        pen.fill(&patch(coat, PI * 1.62, PI * 1.89, &right), shade(coat.mark));
    }
    if points {
        // Many faint layers make the blurred edge of the mask.
        let wide = if coat.muzzle == 2 { 5. } else { 0. };
        for i in 0..14 {
            let grow = 1. - i as f32 / 14.;
            pen.oval((50., 62. - grow * 2.), 15. + wide + grow * 12., 14.5 + grow * 6., Hsla::from(rgb(coat.mark)).opacity(0.17));
        }
    }
    if tabby || spots {
        let mark: Hsla = rgb(coat.mark).into();
        pen.fill(&stripe((50., 17.), (50., 35.), 2.), mark);
        for (a, b) in [((44., 17.), (45.6, 41.)), ((33.5, 20.5), (39.2, 41.)), ((13.4, 53.), (19., 54.6)), ((14.8, 62.), (19.4, 65.))] {
            let dots = stripe(a, b, 2.);
            pen.fill(&dots, mark);
            pen.fill(&mirror(&dots), mark);
        }
    }
    match coat.muzzle {
        1 | 3 => {
            let fur = if coat.muzzle == 1 { milk } else { blend(coat.base, MILK, 0.5) };
            let half: Vec<Dot> = curve((50., 59.8), (47.5, 64.), (43., 64.))
                .chain(curve((43., 64.), (35.5, 64.), (35.6, 70.)))
                .chain(curve((35.6, 70.), (36., 77.6), (50., 77.6)))
                .collect();
            pen.fill(&half.iter().copied().chain(mirror(&half).into_iter().rev()).collect::<Vec<_>>(), fur);
        }
        2 => {
            let half: Vec<Dot> = curve((50., 33.), (48.5, 50.), (43.5, 61.))
                .chain(curve((43.5, 61.), (38., 66.5), (29., 71.5)))
                .chain(curve((29., 71.5), (37., 78.3), (50., 78.3)))
                .collect();
            pen.fill(&half.iter().copied().chain(mirror(&half).into_iter().rev()).collect::<Vec<_>>(), milk);
        }
        _ => {}
    }

    let dark = Hsla::from(rgb(coat.base)).l < 0.45 || points;
    for (x, colour) in [(31.5, coat.left), (68.5, coat.right)] {
        if open {
            eye(pen, x, colour, gaze);
        } else {
            let lid: Vec<Dot> = curve((x - 10., 57.), (x, 65.), (x + 10., 57.)).collect();
            pen.stroke(&lid, 1.9, if dark { milk.opacity(0.8) } else { night });
        }
    }

    let tip: Vec<Dot> = curve((46.8, 64.6), (50., 62.8), (53.2, 64.6))
        .chain(curve((53.2, 64.6), (52.6, 67.), (50., 67.8)))
        .chain(curve((50., 67.8), (47.4, 67.), (46.8, 64.6)))
        .collect();
    pen.fill(&tip, if coat.dark_nose { fade(rgb(0x6a4a46).into(), rgb(0x35272a).into()) } else { fade(rgb(0xeb9a8c).into(), rgb(0xc9695f).into()) });
    let bare = coat.muzzle == 0 && dark;
    let mouth: Vec<Dot> = curve((50., 69.6), (48.8, 72.2), (44.8, 70.6)).collect();
    let line = if bare { milk.opacity(0.42) } else { night.opacity(0.85) };
    pen.stroke(&mouth, 0.9, line);
    pen.stroke(&mirror(&mouth), 0.9, line);
    // Pale over the face, and the colour of the ink outside it.
    for (a, bend, b) in [((29., 65.), (16., 61.5), (2., 62.)), ((32., 70.5), (17., 70.), (5., 76.))] {
        let hair: Vec<Dot> = curve(a, bend, b).collect();
        for side in [hair.clone(), mirror(&hair)] {
            pen.stroke(&side[..7], 0.6, if dark || tabby || spots { milk.opacity(0.75) } else { night.opacity(0.4) });
            pen.stroke(&side[6..], 0.6, t.whisker.opacity(0.6));
        }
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
            head(&mut pen(bounds, window), &coat, look, awake, &t);
        },
    )
    .w(px(width))
    .h(px(width * 0.8))
    .into_any_element()
}

/// Chest and shoulders below a face of the same width.
pub fn shoulders(coat: Coat, width: f32) -> AnyElement {
    canvas(
        |_, _, _| {},
        move |bounds, _, window, _| {
            let mut pen = pen(bounds, window);
            let shape: Vec<Dot> = curve((26., 0.), (20., 16.), (15., 46.)).chain(curve((85., 46.), (80., 16.), (74., 0.))).collect();
            // In the shade of the chin.
            let fur = |colour| fade(blend(colour, 0x6b3f30, 0.36), blend(colour, 0x6b3f30, 0.06));
            pen.fill(&shape, fur(coat.base));
            if coat.sock {
                let bib: Vec<Dot> = curve((38., 0.), (36., 18.), (43., 46.)).chain(curve((57., 46.), (64., 18.), (62., 0.))).collect();
                pen.fill(&bib, fur(MILK));
            }
        },
    )
    .w(px(width))
    .h(px(width * 0.46))
    .into_any_element()
}

/// A front paw hooked over an edge.
pub fn paw(coat: Coat, width: f32) -> AnyElement {
    canvas(
        |_, _, _| {},
        move |bounds, _, window, _| {
            let colour = paws(&coat);
            let mut pen = pen(bounds, window);
            let shape: Vec<Dot> = (0..64)
                .map(|i| {
                    let a = i as f32 / 64. * TAU;
                    let square = |v: f32| v.abs().powf(0.78) * v.signum();
                    (50. + 44. * square(a.cos()), 48. + 42. * square(a.sin()))
                })
                .collect();
            let line = blend(colour, 0x2a1512, 0.42);
            pen.stroke(&shape, 3., line.opacity(0.8));
            pen.fill(&shape, shade(colour));
            for x in [36., 64.] {
                pen.stroke(&curve((x, 64.), (x + (50. - x) * 0.1, 76.), (x, 87.)).collect::<Vec<_>>(), 4., line);
            }
        },
    )
    .w(px(width))
    .h(px(width * 0.94))
    .into_any_element()
}

/// The underside of a paw.
pub fn pads(colour: Hsla, size: f32) -> AnyElement {
    canvas(
        |_, _, _| {},
        move |bounds, _, window, _| {
            let mut pen = pen(bounds, window);
            let pad: Vec<Dot> = curve((50., 44.), (68., 45.), (77., 68.))
                .chain(curve((77., 68.), (80., 86.), (50., 80.)))
                .chain(curve((50., 80.), (20., 86.), (23., 68.)))
                .chain(curve((23., 68.), (32., 45.), (50., 44.)))
                .collect();
            pen.fill(&pad, colour);
            for (x, y) in [(16., 43.), (37., 23.), (63., 23.), (84., 43.)] {
                pen.oval((x, y), 9.5, 12., colour);
            }
        },
    )
    .size(px(size))
    .into_any_element()
}

/// The colour of a cat's front paws.
fn paws(coat: &Coat) -> u32 {
    match () {
        _ if coat.sock => MILK,
        _ if coat.pattern == 4 => coat.mark,
        _ => coat.base,
    }
}
