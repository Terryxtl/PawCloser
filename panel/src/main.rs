//! The settings window of PawCloser. The cat starts it with its own process
//! ID, sends the state on standard input and reads requests from standard
//! output. See `src/panel_win.hpp` for the other end.
#![cfg_attr(not(test), windows_subsystem = "windows")]

mod cat;
mod controls;
mod field;
mod host;
mod icons;
mod pages;
mod theme;

use field::{Submit, TextInput};
use gpui::{
    App, Bounds, Context, Entity, FocusHandle, KeyBinding, QuitMode, SharedString, Subscription,
    TitlebarOptions, WeakEntity, Window, WindowBounds, WindowHandle, WindowOptions, actions, prelude::*, px,
    size,
};
use host::{Coat, Message, State};
use pages::Page;
use std::{collections::HashMap, io::BufRead, time::Duration};
use theme::Theme;

actions!(panel, [Tab, TabBack, Escape]);

pub struct Panel {
    language: i32,
    text: HashMap<String, String>,
    coats: Vec<Coat>,
    state: State,
    page: Page,
    /// The request name of the list that is open.
    open: Option<&'static str>,
    me: WeakEntity<Self>,
    /// The cat whose card is open. None follows the one on duty.
    chosen: Option<usize>,
    name: Entity<TextInput>,
    /// The cat and name the field was last filled with.
    filled: (usize, String),
    awake: bool,
    theme: Theme,
    /// Windows 11 fonts are there.
    variable: bool,
    focus: FocusHandle,
    _watch: Vec<Subscription>,
}

impl Panel {
    fn new(first: Message, state: State, window: &mut Window, cx: &mut Context<Self>) -> Self {
        let theme = Theme::of(state.theme, window.appearance());
        theme.frame(window);
        let name = cx.new(|cx| TextInput::new(theme.on, cx));
        let watch = vec![
            cx.subscribe(&name, |panel, _, _: &Submit, cx| panel.rename(cx)),
            cx.observe(&name, |_, _, cx| cx.notify()),
            cx.observe_window_appearance(window, |_, window, cx| {
                // GPUI resets the title bar right after this call.
                cx.spawn_in(window, async move |panel, cx| {
                    panel.update_in(cx, |panel, window, cx| panel.dress(window, cx))
                })
                .detach_and_log_err(cx);
            }),
        ];
        cx.spawn(async move |panel, cx| {
            for nap in [3400, 5200, 4100, 260, 6100].into_iter().cycle() {
                let clock = cx.background_executor().clone();
                clock.timer(Duration::from_millis(nap)).await;
                for awake in [false, true] {
                    if panel.update(cx, |p, cx| { p.awake = awake; cx.notify() }).is_err() {
                        return;
                    }
                    clock.timer(Duration::from_millis(130)).await;
                }
            }
        })
        .detach();
        let focus = cx.focus_handle();
        window.focus(&focus, cx);
        let mut panel = Self {
            language: first.language,
            text: first.text.unwrap_or_default(),
            coats: first.coats,
            state,
            page: Page::Desk,
            open: None,
            me: cx.weak_entity(),
            chosen: None,
            name,
            filled: (usize::MAX, String::new()),
            awake: true,
            theme,
            variable: theme::variable(cx),
            focus,
            _watch: watch,
        };
        panel.fill(cx);
        panel
    }

    /// Colours for the current choice and the current Windows setting.
    fn dress(&mut self, window: &Window, cx: &mut Context<Self>) {
        self.theme = Theme::of(self.state.theme, window.appearance());
        self.theme.frame(window);
        cx.notify();
    }

    pub fn t(&self, name: &str) -> SharedString {
        self.text.get(name).cloned().unwrap_or_default().into()
    }

    pub fn shown(&self) -> usize {
        self.chosen.unwrap_or(self.state.resident)
    }

    /// Put the name of the open card in the field, unless it is there already.
    fn fill(&mut self, cx: &mut Context<Self>) {
        let id = self.shown();
        let Some(cat) = self.state.cats.iter().find(|c| c.id == id) else { return };
        let wanted = (id, cat.name.clone());
        if self.filled != wanted {
            self.name.update(cx, |field, cx| field.set(&wanted.1, cx));
            self.filled = wanted;
        }
    }

    pub fn choose(&mut self, id: usize, cx: &mut Context<Self>) {
        self.chosen = Some(id);
        self.fill(cx);
        cx.notify();
    }

    pub fn rename(&mut self, cx: &mut Context<Self>) {
        let text = self.name.read(cx).text().to_owned();
        host::send(format!("cat.rename {} {text}", self.shown()));
        // The host may tidy the name or go back to the default. Take whatever
        // comes next, even if it is the same as before.
        self.filled.0 = usize::MAX;
    }

    fn receive(&mut self, message: Message, window: &mut Window, cx: &mut Context<Self>) {
        if let Some(text) = message.text {
            self.text = text;
            self.language = message.language;
            self.coats = message.coats;
            window.set_window_title(&title(&self.text));
        }
        if let Some(state) = message.state {
            if self.open == Some("device") && (state.camera || state.cameras != self.state.cameras) {
                self.unfold(None, cx);
            }
            let theme = std::mem::replace(&mut self.state, state).theme;
            if self.state.theme != theme {
                self.dress(window, cx);
            }
            self.fill(cx);
        }
        if message.raise {
            window.activate_window();
        }
        cx.notify();
    }
}

fn title(text: &HashMap<String, String>) -> String {
    format!("PawCloser · {}", text.get("SettingsTitle").map_or("", |t| t))
}

fn open(first: Message, state: State, cx: &mut App) -> gpui::Task<gpui::Result<WindowHandle<Panel>>> {
    let bounds = Bounds::centered(None, size(px(940.), px(700.)), cx);
    let options = WindowOptions {
        window_bounds: Some(WindowBounds::Windowed(bounds)),
        window_min_size: Some(size(px(820.), px(500.))),
        titlebar: Some(TitlebarOptions {
            title: first.text.as_ref().map(|t| title(t).into()),
            ..Default::default()
        }),
        ..Default::default()
    };
    cx.open_window(options, |window, cx| cx.new(|cx| Panel::new(first, state, window, cx)))
}

fn read() -> async_channel::Receiver<Message> {
    let (sender, receiver) = async_channel::unbounded();
    std::thread::spawn(move || {
        for line in std::io::stdin().lock().lines() {
            let Ok(message) = line.map(|l| serde_json::from_str::<Message>(&l)) else { return };
            // Skip a line from another version. The next state replaces it.
            if let Ok(message) = message
                && sender.send_blocking(message).is_err()
            {
                return;
            }
        }
    });
    receiver
}

/// `--check`: read what the host sends without opening a window, and answer
/// with what is missing.
fn check() {
    let (mut text, mut state) = (None, None);
    for line in std::io::stdin().lock().lines().map_while(Result::ok) {
        match serde_json::from_str::<Message>(&line) {
            Err(error) => return host::send(format!("bad {error}")),
            Ok(message) => {
                text = message.text.map(|t| (t, message.coats.len())).or(text);
                state = message.state.or(state);
            }
        }
        if let (Some((text, coats)), Some(state)) = (&text, &state) {
            let lost: Vec<_> = pages::words().into_iter().filter(|w| !text.contains_key(*w)).collect();
            let whole = state.cats.len() == *coats && state.cats.iter().all(|c| c.id < *coats);
            return host::send(if lost.is_empty() && whole { "ok".into() } else { format!("lost {lost:?}") });
        }
    }
}

fn main() {
    let arguments: Vec<String> = std::env::args().skip(1).collect();
    if let Some(id) = arguments.first().and_then(|a| a.parse().ok()) {
        host::set_host(id);
    }
    if arguments.iter().any(|a| a == "--check") {
        return check();
    }
    let inbox = read();
    gpui_platform::application().with_quit_mode(QuitMode::LastWindowClosed).run(move |cx: &mut App| {
        field::bind(cx);
        cx.bind_keys([KeyBinding::new("tab", Tab, None), KeyBinding::new("shift-tab", TabBack, None), KeyBinding::new("escape", Escape, None)]);
        cx.spawn(async move |cx| {
            // The first two lines are the words and the state.
            let (mut first, mut window) = (None, None);
            while let Ok(mut message) = inbox.recv().await {
                if let Some(window) = &window {
                    let window: &WindowHandle<Panel> = window;
                    if window.update(cx, |panel, window, cx| panel.receive(message, window, cx)).is_err() {
                        break;
                    }
                } else if message.text.is_some() {
                    first = Some(message);
                } else if let Some(state) = message.state.take()
                    && let Some(first) = first.take()
                {
                    match cx.update(|cx| open(first, state, cx)).await {
                        Ok(handle) => {
                            cx.update(|cx| cx.activate(true));
                            // Until this line the cat keeps its full menu.
                            host::send("ready");
                            window = Some(handle);
                        }
                        Err(_) => break,
                    }
                }
            }
            // The cat has left.
            cx.update(|cx| cx.quit());
        })
        .detach();
    });
}
