//! What each page shows. An option the cat would refuse right now is left
//! out, as in its menu.
use crate::{
    Panel, Tab, TabBack, cat,
    controls::{act, card, choice, key, list, note, pick, row, switch},
    host::send,
    theme::font,
};
use gpui::{
    AnyElement, Context, FontWeight, Role, SharedString, Window, div, prelude::*, px,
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

const PAGES: [(Page, &str); 6] = [
    (Page::Desk, "PageDesk"),
    (Page::Cats, "Cats"),
    (Page::Gestures, "PageGestures"),
    (Page::Sound, "PageSound"),
    (Page::Display, "PageDisplay"),
    (Page::General, "PageGeneral"),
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
    fn volume(&self, name: &'static str, level: i32) -> AnyElement {
        let mut steps = vec![self.t("Mute")];
        steps.extend(["25%", "50%", "75%", "100%"].map(SharedString::from));
        choice(name, steps, level, &self.theme).into_any_element()
    }
    fn toggle(&self, request: &str, label: &str, on: bool) -> AnyElement {
        switch(request, self.t(label), on, true, &self.theme).into_any_element()
    }

    fn desk(&self) -> Vec<AnyElement> {
        let (s, t) = (&self.state, &self.theme);
        let calls = div()
            .flex()
            .flex_wrap()
            .gap(px(4.))
            .child(act("call", self.t("Call"), "call", t))
            .child(act("return", self.t("Return"), "return", t));
        let live = list([
            (s.sync || !s.music).then(|| self.toggle("sync", "SyncLabel", s.sync)),
            (s.working && s.sync && !s.quiet && !s.music).then(|| self.toggle("keys", "ShowKeys", s.keys)),
            (!s.sync && !s.music).then(|| self.toggle("typing", "DemoTyping", s.typing)),
            s.working.then(|| {
                self.toggle("music", if s.music_missing { "MusicMissing" } else { "MusicDesk" }, s.music)
            }),
        ]);
        let mut out = vec![calls.into_any_element(), card(live, t).into_any_element()];
        if s.working {
            let levels = self.labels(&["Low", "Standard", "High"]);
            let own = list([
                Some(self.toggle("autonomy", "Autonomy", s.autonomy)),
                s.autonomy.then(|| self.toggle("approach", "AutonomyApproach", s.approach)),
                s.autonomy.then(|| self.toggle("calm", "AutonomyQuiet", s.calm)),
                s.autonomy.then(|| {
                    row(self.t("ActivityLabel"), choice("frequency", levels, s.frequency, t)).into_any_element()
                }),
            ]);
            out.push(card(own, t).into_any_element());
            let standards = self.labels(&["FollowInput", "StandardAnsi", "StandardIso", "StandardJis"]);
            let sizes = self.labels(&["SizeCompact", "SizeTenkeyless", "SizeFull"]);
            let board = vec![
                row(self.t("Keyboard"), choice("standard", standards, s.standard, t)).into_any_element(),
                row(self.t("KeyboardSizeLabel"), choice("board", sizes, s.board, t)).into_any_element(),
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
                .w(px(100.))
                .pt(px(8.))
                .pb(px(6.))
                .px(px(4.))
                .flex()
                .flex_col()
                .items_center()
                .gap(px(4.))
                .rounded(px(12.))
                .border_2()
                .border_color(if on { t.on } else { gpui::transparent_black() })
                .bg(if on { t.card } else { t.card.opacity(0.55) })
                .hover(|style| style.bg(t.card))
                .focus_visible(move |style| style.border_color(ring))
                .on_click(cx.listener(move |panel, _, _, cx| panel.choose(id, cx)))
                // Off the rota means asleep.
                .child(cat::face(coat, 72., self.awake && (here || !each.away), *t))
                .child(
                    div()
                        .max_w_full()
                        .px(px(7.))
                        .rounded_full()
                        .when(here, |d| d.bg(t.on).text_color(t.on_ink))
                        .text_size(px(12.))
                        .truncate()
                        .child(each.name.clone()),
                );
            Some(tile)
        });
        let mut out = vec![div().flex().flex_wrap().gap(px(8.)).children(tiles).into_any_element()];
        if let Some((place, each)) = s.cats.iter().enumerate().find(|(_, c)| c.id == shown) {
            let id = each.id;
            let changed = self.name.read(cx).text() != each.name;
            let name = div()
                .min_h(px(40.)) // with or without the button
                .flex()
                .items_center()
                .gap(px(6.))
                .child(
                    div()
                        .w(px(190.))
                        .h(px(34.))
                        .px(px(10.))
                        .flex()
                        .items_center()
                        .rounded(px(8.))
                        .bg(t.paper)
                        .border_1()
                        .border_color(t.key_edge)
                        .line_height(px(22.))
                        .child(self.name.clone()),
                )
                .when(changed, |d| {
                    d.child(key("rename", self.t("Ok"), true, t).on_click(cx.listener(|panel, _, _, cx| panel.rename(cx))))
                });
            let moves = div()
                .flex()
                .flex_wrap()
                .gap(px(2.))
                .when(id != s.resident && !s.changing, |d| d.child(act("now", self.t("CatNow"), format!("cat.now {id}"), t)))
                .when(place > 0, |d| d.child(act("up", self.t("MoveUp"), format!("cat.up {id}"), t)))
                .when(place + 1 < s.cats.len(), |d| d.child(act("down", self.t("MoveDown"), format!("cat.down {id}"), t)))
                .when(s.cat_volume > 0 && !s.quiet, |d| d.child(act("hear", self.t("HearCat"), format!("cat.hear {id}"), t)));
            out.push(
                card(
                    vec![
                        row(each.breed.clone(), name).into_any_element(),
                        self.toggle(&format!("cat.join {id}"), "CatJoin", !each.away),
                        div().px(px(14.)).py(px(8.)).child(moves).into_any_element(),
                    ],
                    t,
                )
                .into_any_element(),
            );
        }
        let chosen = SHIFTS.iter().position(|(_, minutes)| *minutes == s.minutes).unwrap_or(0) as i32;
        let every = SHIFTS.iter().map(|(name, _)| self.t(name)).collect();
        let shifts = vec![
            row(self.t("Shifts"), choice("shift", every, chosen, t)).into_any_element(),
            self.toggle("animated", "ShiftAnimation", s.animated),
        ];
        out.push(card(shifts, t).into_any_element());
        out
    }

    fn gestures(&self) -> Vec<AnyElement> {
        let (s, t) = (&self.state, &self.theme);
        let numbers = (0..4).map(|i| SharedString::from(i.to_string())).collect();
        let levels = self.labels(&["Low", "Standard", "High"]);
        let camera = list([
            Some(switch("camera", self.t("CameraLabel"), s.camera, s.camera || !s.quiet, t).into_any_element()),
            (!s.camera).then(|| row(self.t("DeviceNumber"), choice("device", numbers, s.device, t)).into_any_element()),
            Some(row(self.t("Sensitivity"), choice("sensitivity", levels, s.sensitivity, t)).into_any_element()),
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
            div().w_full().rounded(px(14.)).bg(t.card).flex().flex_wrap().children(each).into_any_element(),
        ]
    }

    fn sound(&self) -> Vec<AnyElement> {
        let (s, t) = (&self.state, &self.theme);
        let tones = self.labels(&["ToneClassic", "ToneSoft", "ToneCrisp"]);
        let samples = div()
            .flex()
            .flex_wrap()
            .gap(px(2.))
            .when(s.key_volume > 0, |d| d.child(act("try-key", self.t("HearKey"), "try 0", t)))
            .when(s.mouse_volume > 0, |d| {
                d.child(act("try-click", self.t("HearClick"), "try 1", t))
                    .child(act("try-wheel", self.t("HearWheel"), "try 2", t))
            });
        let desk = list([
            Some(self.toggle("sound", "SoundToggle", s.sound)),
            Some(row(self.t("ToneMenu"), choice("tone", tones, s.tone, t)).into_any_element()),
            Some(row(self.t("KeyVolume"), self.volume("key.volume", s.key_volume)).into_any_element()),
            Some(row(self.t("MouseVolume"), self.volume("mouse.volume", s.mouse_volume)).into_any_element()),
            (!s.quiet && s.key_volume + s.mouse_volume > 0)
                .then(|| div().px(px(14.)).py(px(8.)).child(samples).into_any_element()),
        ]);
        let cat = vec![row(self.t("CatVolume"), self.volume("cat.volume", s.cat_volume)).into_any_element()];
        vec![card(desk, t).into_any_element(), card(cat, t).into_any_element()]
    }

    fn display(&self) -> Vec<AnyElement> {
        let (s, t) = (&self.state, &self.theme);
        let sizes = [40, 100, 140].map(|n| (SharedString::from(format!("{n}%")), n)).to_vec();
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
            Some(row(self.t("SizeLabel"), pick("scale", sizes, s.scale, t)).into_any_element()),
            (screens.len() > 1).then(|| row(self.t("Display"), pick("display", screens, current, t)).into_any_element()),
            Some(self.toggle("pass", "ClickThrough", s.pass)),
            Some(div().px(px(14.)).py(px(8.)).flex().child(act("reset", self.t("ResetPlace"), "reset", t)).into_any_element()),
        ]);
        let mut scopes = vec![(self.t("Off"), 0), (self.t("ScopeAll"), 1)];
        if !s.apps.is_empty() {
            scopes.push((self.t("ScopeSome"), 2));
        }
        let mut hide = vec![row(self.t("FullscreenLabel"), pick("fullscreen", scopes, s.fullscreen, t)).into_any_element()];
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
                .child(key(("app", i), self.t("AppRemove"), false, t).on_click(move |_, _, _| send(&request)))
                .into_any_element()
        }));
        if s.apps.len() < 16 {
            hide.push(div().px(px(14.)).py(px(8.)).flex().child(act("add", self.t("AppAddLabel"), "app.add", t)).into_any_element());
        }
        let streams = self.labels(&["Off", "StreamClear", "StreamGreen"]);
        let stream = vec![row(self.t("Streaming"), choice("stream", streams, s.stream, t)).into_any_element()];
        [place, hide, stream].map(|rows| card(rows, t).into_any_element()).into()
    }

    fn general(&self) -> Vec<AnyElement> {
        let (s, t) = (&self.state, &self.theme);
        let mut languages = vec![self.t("FollowSystem")];
        languages.extend(LANGUAGES.map(SharedString::from));
        let themes = self.labels(&["FollowSystem", "ThemeLight", "ThemeDark"]);
        let gpus = self.labels(&["GpuAuto", "GpuFast", "GpuLow", "GpuSystem"]);
        let first = vec![
            row(self.t("LanguageMenu"), choice("language", languages, s.language, t)).into_any_element(),
            row(self.t("ThemeLabel"), choice("theme", themes, s.theme, t)).into_any_element(),
            self.toggle("startup", "StartWithWindows", s.startup),
        ];
        let gpu = list([
            Some(row(self.t("GpuLabel"), choice("gpu", gpus, s.gpu, t)).into_any_element()),
            (s.gpu == 0).then(|| self.toggle("saver", "GpuSaver", s.saver)),
            (!s.gpu_name.is_empty())
                .then(|| div().px(px(16.)).py(px(10.)).child(note(s.gpu_name.clone(), t.soft)).into_any_element()),
        ]);
        let measure = if s.measuring { "StatsRestart" } else { "StatsStart" };
        let frames = div()
            .px(px(14.))
            .py(px(8.))
            .flex()
            .flex_wrap()
            .gap(px(8.))
            .child(act("measure", self.t(measure), "measure", t))
            .when(s.measured, |d| d.child(act("report", self.t("StatsShow"), "report", t)))
            .into_any_element();
        vec![
            card(first, t).into_any_element(),
            card(gpu, t).into_any_element(),
            card(vec![frames], t).into_any_element(),
            div().flex().child(act("quit", self.t("Quit"), "quit", t)).into_any_element(),
        ]
    }

    /// The cat on duty leans over the rim, as it does on the desktop.
    fn sidebar(&self, cx: &mut Context<Self>) -> AnyElement {
        const WIDTH: f32 = 208.;
        const LEDGE: f32 = 138.;
        let (s, t) = (&self.state, &self.theme);
        let mut top = div().relative().w_full().h(px(LEDGE + 26.));
        if let Some(coat) = self.coats.get(s.resident).copied() {
            let paws = cat::paws(&coat);
            let centre = |width: f32| px((WIDTH - width) / 2.);
            top = top
                .child(
                    div()
                        .absolute()
                        .w_full()
                        .h(px(LEDGE))
                        .overflow_hidden()
                        .child(div().absolute().left(centre(128.)).top(px(98.)).child(cat::shoulders(coat, 128.)))
                        .child(div().absolute().left(centre(132.)).top(px(14.)).child(cat::face(coat, 132., self.awake, *t))),
                )
                .child(
                    div()
                        .absolute()
                        .top(px(LEDGE))
                        .w_full()
                        .h(px(7.))
                        .bg(t.rim)
                        .child(div().w_full().h(px(2.)).bg(t.rim_light)),
                )
                .children([26., WIDTH - 26. - 34.].map(|left| {
                    div().absolute().left(px(left)).top(px(LEDGE - 15.)).child(cat::paw(paws.0, paws.1, 34.))
                }));
        }
        let name = s.cats.iter().find(|c| c.id == s.resident).map(|c| c.name.clone()).unwrap_or_default();
        let tabs = PAGES.iter().filter(|(page, _)| s.working || !matches!(page, Page::Cats | Page::Gestures | Page::Sound)).map(
            |(page, label)| {
                let page = *page;
                let on = page == self.page;
                key(*label, self.t(label), on, t)
                    .role(Role::Tab)
                    .aria_selected(on)
                    .w_full()
                    .on_click(cx.listener(move |panel, _, _, cx| {
                        panel.page = page;
                        cx.notify();
                    }))
            },
        );
        div()
            .flex_none()
            .w(px(WIDTH))
            .h_full()
            .bg(t.side)
            .flex()
            .flex_col()
            .child(top)
            .child(div().w_full().px(px(12.)).text_center().font_weight(FontWeight::BOLD).text_size(px(16.)).truncate().child(name))
            .child(
                div()
                    .id("tabs")
                    .flex_1()
                    .min_h_0()
                    .overflow_y_scroll()
                    .px(px(16.))
                    .py(px(12.))
                    .flex()
                    .flex_col()
                    .gap(px(2.))
                    .children(tabs),
            )
            // On every page, for as long as the camera runs.
            .when(s.camera, |d| {
                d.child(
                    div().p(px(16.)).child(key("stop", self.t("CameraStop"), true, t).w_full().on_click(|_, _, _| send("camera 0"))),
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
        let title = PAGES.iter().find(|(page, _)| *page == self.page).map(|(_, name)| self.t(name)).unwrap_or_default();
        let t = self.theme;
        div()
            .track_focus(&self.focus)
            .on_action(|_: &Tab, window, cx| window.focus_next(cx))
            .on_action(|_: &TabBack, window, cx| window.focus_prev(cx))
            // The faces follow the pointer.
            .on_mouse_move(cx.listener(|_, _, _, cx| cx.notify()))
            .size_full()
            .flex()
            .bg(t.paper)
            .text_color(t.ink)
            .text_size(px(14.))
            .font_family(font(self.language))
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
                            .px(px(24.))
                            .py(px(20.))
                            .flex()
                            .flex_col()
                            .gap(px(14.))
                            .child(div().text_size(px(22.)).font_weight(FontWeight::BOLD).child(title))
                            .children(body),
                    ),
            )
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
