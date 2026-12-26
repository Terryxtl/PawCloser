//! What each page shows. An option the cat would refuse right now is left
//! out, as in its menu.
use crate::{
    Escape, Panel, Tab, TabBack, cat,
    controls::{act, button, buttons, card, list, note, row, sheet, switch},
    host::send,
    icons::{self, icon},
    theme::{Ramp, font},
};
use gpui::{
    AnyElement, Context, FontWeight, MouseButton, Role, SharedString, Window, div, prelude::*, px,
};

#[derive(Clone, Copy, PartialEq)]
pub enum Page {
    Desk,
    Cats,
    Gestures,
    Sound,
    Display,
    General,
}

const PAGES: [(Page, &str, &str); 6] = [
    (Page::Desk, "PageDesk", icons::DESK),
    (Page::Cats, "Cats", icons::CATS),
    (Page::Gestures, "PageGestures", icons::HAND),
    (Page::Sound, "PageSound", icons::SOUND),
    (Page::Display, "PageDisplay", icons::DISPLAY),
    (Page::General, "PageGeneral", icons::GENERAL),
];
const GESTURES: [&str; 12] = [
    "GestureBeckon", "GestureTrack", "GestureFive", "GesturePet", "GesturePush", "GestureWave",
    "GesturePinch", "GestureThumb", "GesturePeace", "GestureFist", "GestureHeart", "GesturePounce",
];
const HEART: usize = 10;
const SHIFTS: [(&str, i32); 5] = [("Off", 0), ("Every15", 15), ("Every30", 30), ("Every60", 60), ("Every120", 120)];
/// Each language under its own name, in the order of `paw::Language`.
const LANGUAGES: [&str; 9] = [
    "简体中文", "繁體中文", "English", "日本語", "한국어", "Français", "Deutsch", "Español", "Português (Brasil)",
];

impl Panel {
    fn labels(&self, names: &[&str]) -> Vec<SharedString> {
        names.iter().map(|n| self.t(n)).collect()
    }
    /// Options numbered from zero.
    fn choice(&self, name: &'static str, labels: Vec<SharedString>, chosen: i32) -> AnyElement {
        self.pick(name, labels.into_iter().zip(0..).collect(), chosen)
    }
    fn toggle(&self, request: &str, label: &str, on: bool) -> AnyElement {
        switch(request, self.t(label), on, true, &self.theme).into_any_element()
    }

    fn desk(&self) -> Vec<AnyElement> {
        let (s, t) = (&self.state, &self.theme);
        let live = list([
            (s.sync || !s.dj).then(|| self.toggle("sync", "SyncLabel", s.sync)),
            (s.working && s.sync && !s.quiet && !s.dj).then(|| self.toggle("keys", "ShowKeys", s.keys)),
            (!s.sync && !s.dj).then(|| self.toggle("typing", "DemoTyping", s.typing)),
            s.working.then(|| {
                self.toggle("music", if s.music_missing { "MusicMissing" } else { "MusicDesk" }, s.music)
            }),
        ]);
        let mut out = vec![card(live, t).into_any_element()];
        if s.working {
            let levels = self.labels(&["Low", "Standard", "High"]);
            let own = list([
                Some(self.toggle("autonomy", "Autonomy", s.autonomy)),
                s.autonomy.then(|| self.toggle("approach", "AutonomyApproach", s.approach)),
                s.autonomy.then(|| self.toggle("calm", "AutonomyQuiet", s.calm)),
                s.autonomy.then(|| {
                    row(self.t("ActivityLabel"), self.choice("frequency", levels, s.frequency)).into_any_element()
                }),
            ]);
            out.push(card(own, t).into_any_element());
            let standards = self.labels(&["FollowInput", "StandardAnsi", "StandardIso", "StandardJis"]);
            let sizes = self.labels(&["SizeCompact", "SizeTenkeyless", "SizeFull"]);
            let board = vec![
                row(self.t("Keyboard"), self.choice("standard", standards, s.standard)).into_any_element(),
                row(self.t("KeyboardSizeLabel"), self.choice("board", sizes, s.board)).into_any_element(),
            ];
            out.push(card(board, t).into_any_element());
        }
        out
    }

    fn cats(&self, cx: &mut Context<Self>) -> Vec<AnyElement> {
        let (s, t) = (&self.state, &self.theme);
        let shown = self.shown();
        let tiles = s.cats.iter().filter_map(|each| {
            let coat = *self.coats.get(each.id)?;
            let id = each.id;
            let on = id == shown;
            let here = id == s.resident;
            let ring = t.ink;
            let tile = div()
                .id(("cat", id))
                .role(Role::RadioButton)
                .aria_label(each.name.clone())
                .aria_selected(on)
                .tab_index(0)
                .cursor_pointer()
                .min_w_0()
                .pt(px(8.))
                .pb(px(8.))
                .px(px(4.))
                .flex()
                .flex_col()
                .items_center()
                .gap(px(6.))
                .rounded(px(14.))
                .border_2()
                .border_color(if on { t.on } else { t.line })
                .bg(if on { t.card } else { t.card.opacity(0.6) })
                .hover(|style| style.bg(t.card))
                .focus_visible(move |style| style.border_color(ring))
                .on_click(cx.listener(move |panel, _, _, cx| panel.choose(id, cx)))
                // Off the rota means asleep.
                .child(cat::face(coat, 74., self.awake && (here || !each.away), *t))
                .child(
                    div()
                        .max_w_full()
                        .px(px(8.))
                        .rounded_full()
                        .when(here, |d| d.bg(t.on.opacity(0.22)))
                        .caption()
                        .truncate()
                        .child(each.name.clone()),
                );
            Some(tile)
        });
        let mut out = vec![div().grid().grid_cols(6).gap(px(8.)).children(tiles).into_any_element()];
        if let Some((place, each)) = s.cats.iter().enumerate().find(|(_, c)| c.id == shown) {
            let id = each.id;
            let changed = self.name.read(cx).text() != each.name;
            let name = div()
                .min_h(px(36.)) // with or without the button
                .flex()
                .items_center()
                .gap(px(6.))
                .child(
                    div()
                        .w(px(190.))
                        .h(px(32.))
                        .px(px(11.))
                        .flex()
                        .items_center()
                        .rounded(px(9.))
                        .bg(t.well)
                        .line_height(px(20.))
                        .child(self.name.clone()),
                )
                .when(changed, |d| {
                    d.child(button("rename", None, self.t("Ok"), true, t).on_click(cx.listener(|panel, _, _, cx| panel.rename(cx))))
                });
            let moves = buttons()
                .when(id != s.resident && !s.changing, |d| d.child(act("now", icons::SWAP, self.t("CatNow"), format!("cat.now {id}"), t)))
                .when(place > 0, |d| d.child(act("up", icons::UP, self.t("MoveUp"), format!("cat.up {id}"), t)))
                .when(place + 1 < s.cats.len(), |d| d.child(act("down", icons::DOWN, self.t("MoveDown"), format!("cat.down {id}"), t)))
                .when(s.cat_volume > 0 && !s.quiet, |d| d.child(act("hear", icons::PLAY, self.t("HearCat"), format!("cat.hear {id}"), t)));
            out.push(
                card(
                    vec![
                        row(SharedString::from(each.breed.clone()), name).into_any_element(),
                        self.toggle(&format!("cat.join {id}"), "CatJoin", !each.away),
                        moves.into_any_element(),
                    ],
                    t,
                )
                .into_any_element(),
            );
        }
        let chosen = SHIFTS.iter().position(|(_, minutes)| *minutes == s.minutes).unwrap_or(0) as i32;
        let every = SHIFTS.iter().map(|(name, _)| self.t(name)).collect();
        let shifts = vec![
            row(self.t("Shifts"), self.choice("shift", every, chosen)).into_any_element(),
            self.toggle("animated", "ShiftAnimation", s.animated),
        ];
        out.push(card(shifts, t).into_any_element());
        out
    }

    fn gestures(&self) -> Vec<AnyElement> {
        let (s, t) = (&self.state, &self.theme);
        let source = match s.cameras.as_slice() {
            [] => note(self.t("NoCamera"), t.soft).into_any_element(),
            [(name, _)] => div().max_w(px(390.)).truncate().child(name.clone()).into_any_element(),
            cameras => {
                let options = cameras.iter().map(|(name, id)| (name.clone().into(), *id)).collect();
                self.pick("device", options, s.device)
            }
        };
        let levels = self.labels(&["Low", "Standard", "High"]);
        let camera = list([
            Some(switch("camera", self.t("CameraLabel"), s.camera, s.camera || (!s.quiet && !s.cameras.is_empty()), t).into_any_element()),
            (!s.camera).then(|| row(self.t("CameraSource"), source).into_any_element()),
            Some(row(self.t("Sensitivity"), self.choice("sensitivity", levels, s.sensitivity)).into_any_element()),
            Some(self.toggle("mirror", "Mirror", s.mirror)),
            (s.cat_volume > 0).then(|| self.toggle("purr", "PurrOnPet", s.purr)),
        ]);
        let each = s.gestures.iter().zip(GESTURES).enumerate().map(|(i, (on, name))| {
            // The second hand is asked for when the camera starts.
            let free = i != HEART || !s.camera;
            div().w(gpui::relative(0.5)).child(switch(format!("gesture {}", i + 1), self.t(name), *on, free, t))
        });
        vec![
            note(self.t("GestureOptions"), t.soft).into_any_element(),
            card(camera, t).into_any_element(),
            sheet(t).py(px(4.)).flex().flex_wrap().children(each).into_any_element(),
        ]
    }

    fn sound(&self) -> Vec<AnyElement> {
        let (s, t) = (&self.state, &self.theme);
        let tones = self.labels(&["ToneClassic", "ToneSoft", "ToneCrisp"]);
        let samples = buttons()
            .when(s.key_volume > 0, |d| d.child(act("try-key", icons::PLAY, self.t("HearKey"), "try 0", t)))
            .when(s.mouse_volume > 0, |d| {
                d.child(act("try-click", icons::PLAY, self.t("HearClick"), "try 1", t))
                    .child(act("try-wheel", icons::PLAY, self.t("HearWheel"), "try 2", t))
            });
        let desk = list([
            Some(self.toggle("sound", "SoundToggle", s.sound)),
            Some(row(self.t("ToneMenu"), self.choice("tone", tones, s.tone)).into_any_element()),
            Some(row(self.t("KeyVolume"), self.volume("key.volume", s.key_volume)).into_any_element()),
            Some(row(self.t("MouseVolume"), self.volume("mouse.volume", s.mouse_volume)).into_any_element()),
            (!s.quiet && s.key_volume + s.mouse_volume > 0).then(|| samples.into_any_element()),
        ]);
        let cat = vec![row(self.t("CatVolume"), self.volume("cat.volume", s.cat_volume)).into_any_element()];
        vec![card(desk, t).into_any_element(), card(cat, t).into_any_element()]
    }

    fn display(&self) -> Vec<AnyElement> {
        let (s, t) = (&self.state, &self.theme);
        let screens: Vec<_> = s
            .screens
            .iter()
            .map(|each| {
                let mut label = format!("{} · {} × {}", each.number, each.width, each.height);
                if each.primary {
                    label += &format!(" · {}", self.t("DisplayPrimary"));
                }
                (SharedString::from(label), each.number)
            })
            .collect();
        let current = s.screens.iter().find(|each| each.current).map_or(-1, |each| each.number);
        let place = list([
            Some(row(self.t("SizeLabel"), self.scale(s.scale)).into_any_element()),
            (screens.len() > 1).then(|| row(self.t("Display"), self.pick("display", screens, current)).into_any_element()),
            Some(self.toggle("pass", "ClickThrough", s.pass)),
            Some(buttons().child(act("reset", icons::TARGET, self.t("ResetPlace"), "reset", t)).into_any_element()),
        ]);
        let mut scopes = vec![(self.t("Off"), 0), (self.t("ScopeAll"), 1)];
        if !s.apps.is_empty() {
            scopes.push((self.t("ScopeSome"), 2));
        }
        let mut hide = vec![row(self.t("FullscreenLabel"), self.pick("fullscreen", scopes, s.fullscreen)).into_any_element()];
        hide.extend(s.apps.iter().enumerate().map(|(i, path)| {
            let (folder, file) = path.rsplit_once('\\').unwrap_or(("", path));
            let request = format!("app.remove {path}");
            div()
                .px(px(16.))
                .py(px(8.))
                .flex()
                .items_center()
                .gap(px(12.))
                .child(
                    div()
                        .flex_1()
                        .min_w_0()
                        .child(div().truncate().child(file.to_owned()))
                        .child(note(folder.to_owned(), t.soft).truncate()),
                )
                .child(button(("app", i), None, self.t("AppRemove"), false, t).on_click(move |_, _, _| send(&request)))
                .into_any_element()
        }));
        if s.apps.len() < 16 {
            hide.push(buttons().child(act("add", icons::PLUS, self.t("AppAddLabel"), "app.add", t)).into_any_element());
        }
        let streams = self.labels(&["Off", "StreamClear", "StreamGreen"]);
        let stream = vec![row(self.t("Streaming"), self.choice("stream", streams, s.stream)).into_any_element()];
        [place, hide, stream].map(|rows| card(rows, t).into_any_element()).into()
    }

    fn general(&self) -> Vec<AnyElement> {
        let (s, t) = (&self.state, &self.theme);
        let mut languages = vec![self.t("FollowSystem")];
        languages.extend(LANGUAGES.map(SharedString::from));
        let themes = self.labels(&["FollowSystem", "ThemeLight", "ThemeDark"]);
        let gpus = self.labels(&["GpuAuto", "GpuFast", "GpuLow", "GpuSystem"]);
        let first = vec![
            row(self.t("LanguageMenu"), self.choice("language", languages, s.language)).into_any_element(),
            row(self.t("ThemeLabel"), self.choice("theme", themes, s.theme)).into_any_element(),
            self.toggle("startup", "StartWithWindows", s.startup),
        ];
        let graphics = div()
            .child(self.t("GpuLabel"))
            .when(!s.gpu_name.is_empty(), |d| d.child(note(s.gpu_name.clone(), t.soft)));
        let gpu = list([
            Some(row(graphics, self.choice("gpu", gpus, s.gpu)).into_any_element()),
            (s.gpu == 0).then(|| self.toggle("saver", "GpuSaver", s.saver)),
        ]);
        let measure = if s.measuring { "StatsRestart" } else { "StatsStart" };
        let frames = buttons()
            .child(act("measure", icons::TIMER, self.t(measure), "measure", t))
            .when(s.measured, |d| d.child(act("report", icons::REPORT, self.t("StatsShow"), "report", t)))
            .into_any_element();
        vec![
            card(first, t).into_any_element(),
            card(gpu, t).into_any_element(),
            card(vec![frames], t).into_any_element(),
            div().flex().child(act("quit", icons::POWER, self.t("Quit"), "quit", t)).into_any_element(),
        ]
    }

    /// The cat on duty hangs over the edge of the page list.
    fn sidebar(&self, cx: &mut Context<Self>) -> AnyElement {
        const WIDTH: f32 = 216.;
        const FACE: f32 = 148.;
        const EDGE: f32 = 138.;
        let (s, t) = (&self.state, &self.theme);
        let coat = self.coats.get(s.resident).copied();
        let left = |width: f32| px((WIDTH - width) / 2.);
        let behind = coat.map(|coat| {
            div()
                .absolute()
                .top_0()
                .left_0()
                .w_full()
                .h(px(EDGE + 20.))
                .overflow_hidden()
                .child(div().absolute().left(left(FACE)).top(px(112.)).child(cat::shoulders(coat, FACE)))
                .child(div().absolute().left(left(FACE)).top(px(8.)).child(cat::face(coat, FACE, self.awake, *t)))
        });
        let paws = coat.into_iter().flat_map(|coat| {
            [44., WIDTH - 44. - 32.].map(|x| div().absolute().left(px(x)).top(px(EDGE - 14.)).child(cat::paw(coat, 32.)))
        });
        let name = s.cats.iter().find(|c| c.id == s.resident).map(|c| c.name.clone()).unwrap_or_default();
        let tabs = PAGES
            .iter()
            .filter(|(page, ..)| s.working || !matches!(page, Page::Cats | Page::Gestures | Page::Sound))
            .map(|(page, label, shape)| self.tab(*page, label, shape, cx));
        div()
            .relative()
            .flex_none()
            .w(px(WIDTH))
            .h_full()
            .bg(t.side)
            .flex()
            .flex_col()
            .children(behind)
            .child(
                sheet(t)
                    .id("tabs")
                    .role(Role::TabList)
                    .mt(px(EDGE))
                    .mx(px(12.))
                    .mb(px(12.))
                    .w(px(WIDTH - 24.))
                    .min_h_0()
                    .overflow_y_scroll()
                    .px(px(6.))
                    .pb(px(6.))
                    .flex()
                    .flex_col()
                    .gap(px(2.))
                    .child(
                        div()
                            .flex_none()
                            .w_full()
                            .pt(px(22.))
                            .pb(px(8.))
                            .px(px(8.))
                            .text_center()
                            .font_weight(FontWeight::SEMIBOLD)
                            .truncate()
                            .child(name),
                    )
                    .children(tabs),
            )
            .children(paws)
            // On every page, for as long as the camera runs.
            .when(s.camera, |d| {
                d.child(div().flex_1()).child(
                    div().px(px(10.)).pb(px(12.)).child(
                        button("stop", Some(icons::CAMERA), self.t("CameraStop"), true, t)
                            .w_full()
                            .on_click(|_, _, _| send("camera 0")),
                    ),
                )
            })
            .into_any_element()
    }

    fn tab(&self, page: Page, label: &'static str, shape: &'static str, cx: &mut Context<Self>) -> AnyElement {
        let t = &self.theme;
        let on = page == self.page;
        let ring = t.ink;
        let hover = t.well.opacity(0.7);
        div()
            .id(label)
            .role(Role::Tab)
            .aria_label(self.t(label))
            .aria_selected(on)
            .tab_index(0)
            .cursor_pointer()
            .flex_none()
            .h(px(38.))
            .px(px(10.))
            .flex()
            .items_center()
            .gap(px(11.))
            .rounded(px(11.))
            .border_2()
            .border_color(gpui::transparent_black())
            .focus_visible(move |s| s.border_color(ring))
            .when(on, |d| d.bg(t.on.opacity(0.17)))
            .when(!on, |d| d.hover(move |s| s.bg(hover)))
            .child(icon(shape, 18., if on { t.on } else { t.soft }))
            .child(div().min_w_0().truncate().child(self.t(label)))
            .on_click(cx.listener(move |panel, _, _, cx| {
                panel.page = page;
                cx.notify();
            }))
            .into_any_element()
    }

    /// The name of the page, and on the first one the two calls to the cat.
    fn header(&self) -> AnyElement {
        let t = &self.theme;
        let title = PAGES.iter().find(|(page, ..)| *page == self.page).map(|(_, name, _)| self.t(name)).unwrap_or_default();
        div()
            .min_h(px(36.))
            .px(px(2.))
            .flex()
            .flex_wrap()
            .items_center()
            .justify_between()
            .gap(px(8.))
            .child(div().title().font_family(font(self.language, true, self.variable)).font_weight(FontWeight::SEMIBOLD).child(title))
            .when(self.page == Page::Desk, |d| {
                d.child(
                    div()
                        .flex()
                        .gap(px(4.))
                        .child(act("return", icons::BACK, self.t("Return"), "return", t))
                        .child(button("call", Some(icons::COME), self.t("Call"), true, t).on_click(|_, _, _| send("call"))),
                )
            })
            .into_any_element()
    }
}

impl Render for Panel {
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        // Without the 3D desk these pages have nothing to change.
        if !self.state.working && matches!(self.page, Page::Cats | Page::Gestures | Page::Sound) {
            self.page = Page::Desk;
        }
        let label = self.t("RenameTitle");
        self.name.update(cx, |field, _| field.label = label);
        let body = match self.page {
            Page::Desk => self.desk(),
            Page::Cats => self.cats(cx),
            Page::Gestures => self.gestures(),
            Page::Sound => self.sound(),
            Page::Display => self.display(),
            Page::General => self.general(),
        };
        let t = self.theme;
        div()
            .track_focus(&self.focus)
            .on_action(|_: &Tab, window, cx| window.focus_next(cx))
            .on_action(|_: &TabBack, window, cx| window.focus_prev(cx))
            .on_action(cx.listener(|panel, _: &Escape, _, cx| panel.unfold(None, cx)))
            // The faces follow the pointer.
            .on_mouse_move(cx.listener(|_, _, _, cx| cx.notify()))
            .relative()
            .size_full()
            .flex()
            .bg(t.paper)
            .text_color(t.ink)
            .body()
            .font_family(font(self.language, false, self.variable))
            .child(self.sidebar(cx))
            .child(
                div()
                    .id(("page", self.page as usize))
                    .flex_1()
                    .min_w_0()
                    .h_full()
                    .overflow_y_scroll()
                    .child(
                        div()
                            .w_full()
                            .max_w(px(760.))
                            .mx_auto()
                            .px(px(24.))
                            .py(px(20.))
                            .flex()
                            .flex_col()
                            .gap(px(14.))
                            .child(self.header())
                            .children(body),
                    ),
            )
            // Under the open list, so that a press elsewhere only closes it.
            .when(self.open.is_some(), |d| {
                d.child(
                    div()
                        .absolute()
                        .inset_0()
                        .occlude()
                        .on_mouse_down(MouseButton::Left, cx.listener(|panel, _, _, cx| panel.unfold(None, cx))),
                )
            })
    }
}

/// Every line the window can ask the host for, collected from the source, so
/// that a renamed line cannot leave a blank label behind.
pub fn words() -> Vec<&'static str> {
    let code = include_str!("pages.rs");
    let mut found = vec!["SettingsTitle"];
    for piece in code.split('"').skip(1).step_by(2) {
        let name = piece.as_bytes();
        if name.len() > 2 && name[0].is_ascii_uppercase() && name[1].is_ascii_lowercase()
            && name.iter().all(|c| c.is_ascii_alphanumeric())
        {
            found.push(piece);
        }
    }
    found.retain(|w| !LANGUAGES.contains(w));
    found
}

#[cfg(test)]
mod tests {
    #[test]
    fn every_line_is_translated() {
        let table = include_str!("../../src/text.hpp");
        let words = super::words();
        assert!(words.len() > 60, "{}", words.len());
        for word in words {
            assert!(table.contains(&format!("X({word},")), "{word}");
        }
    }
}
