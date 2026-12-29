use asodu_gpui::animation::{SlideMotionState, load_animations};
use asodu_gpui::ffi::{Backend, ChannelView, ComputedMode, Snapshot};
use asodu_gpui::presentation::active_limits_text;
use asodu_gpui::slides::{load_slides, slides_dir};
use gpui::{prelude::*, *};
use gpui_kit::component::{TitleBar, button::Button};
use std::path::PathBuf;
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

use crate::assets::{APP_ICON, AppAssets};
use crate::render::{SlideViewData, slide_view, trend_view};
use crate::theme::{self, Theme};

actions!(
    asodu,
    [
        ShowOverview,
        ShowSlides,
        ShowTrends,
        ShowProcessing,
        ShowReports,
        NextSlide,
        PreviousSlide
    ]
);

type SharedBackend = Arc<Mutex<Backend>>;
type SlideList = Vec<Arc<SlideViewData>>;

struct LoadedDemo {
    backend: SharedBackend,
    slides: SlideList,
    snapshot: Arc<Snapshot>,
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Page {
    Overview,
    Slides,
    Trends,
    Processing,
    Reports,
}

impl Page {
    fn title(self) -> &'static str {
        match self {
            Self::Overview => "Overview",
            Self::Slides => "Color slides",
            Self::Trends => "Trends",
            Self::Processing => "Processing",
            Self::Reports => "Shift reports",
        }
    }
}

pub struct DemoState {
    backend: Option<SharedBackend>,
    slides: SlideList,
    motion: Vec<SlideMotionState>,
    snapshot: Arc<Snapshot>,
    trends: Vec<Vec<f64>>,
    status: String,
    motion_healthy: bool,
    started: Instant,
    last_persist: f64,
    last_motion: f64,
    _poll: Task<()>,
    _motion_tick: Task<()>,
}

impl DemoState {
    fn new(window: &Window, cx: &mut Context<Self>) -> Self {
        let (backend, slides, snapshot, status) = match Self::load() {
            Ok(loaded) => (
                Some(loaded.backend),
                loaded.slides,
                loaded.snapshot,
                String::new(),
            ),
            Err(error) => (None, Vec::new(), Arc::new(Snapshot::default()), error),
        };
        let trends = vec![Vec::new(); snapshot.channels.len()];
        let motion = slides
            .iter()
            .map(|data| SlideMotionState::new(&data.animations))
            .collect();
        let motion_healthy = backend.is_some();
        let poll = Self::start_polling(window, cx);
        let motion_tick = Self::start_motion_tick(window, cx);
        Self {
            backend,
            slides,
            motion,
            snapshot,
            trends,
            status,
            motion_healthy,
            started: Instant::now(),
            last_persist: 0.0,
            last_motion: 0.0,
            _poll: poll,
            _motion_tick: motion_tick,
        }
    }

    fn load() -> Result<LoadedDemo, String> {
        let slide_models = load_slides(&slides_dir())?;
        let animation_models = load_animations(&slide_models)?;
        let database = database_path()?;
        let mut backend = Backend::new(&database)?;
        let mut slides = SlideList::with_capacity(slide_models.len());
        for (index, (slide, animations)) in
            slide_models.into_iter().zip(animation_models).enumerate()
        {
            let file = format!("mel_{:02}.json", index + 1);
            let mapping = backend.load_indicators(index, &file, slide.width, slide.height)?;
            slides.push(Arc::new(SlideViewData {
                slide: Arc::new(slide),
                mapping: Arc::new(mapping),
                animations: Arc::new(animations),
            }));
        }
        let snapshot = Arc::new(backend.snapshot()?);
        Ok(LoadedDemo {
            backend: Arc::new(Mutex::new(backend)),
            slides,
            snapshot,
        })
    }

    fn start_polling(window: &Window, cx: &mut Context<Self>) -> Task<()> {
        cx.spawn_in(window, async move |this, cx| {
            loop {
                let job = this.read_with(cx, |state, _| {
                    let backend = state.backend.clone()?;
                    let elapsed = state.started.elapsed().as_secs_f64();
                    let persist = elapsed - state.last_persist >= 0.5;
                    Some((backend, elapsed, persist))
                });
                let Ok(Some((backend, elapsed, persist))) = job else {
                    break;
                };
                let result = cx
                    .background_spawn(async move {
                        let mut backend = backend
                            .lock()
                            .map_err(|_| "native backend lock is poisoned".to_string())?;
                        backend.advance(elapsed)?;
                        if persist {
                            backend.persist(elapsed)?;
                        }
                        backend.snapshot()
                    })
                    .await;
                let apply = this.update_in(cx, |state, _, cx| {
                    match result {
                        Ok(snapshot) => state.apply_snapshot(snapshot, elapsed, persist),
                        Err(error) => {
                            state.status = error;
                            state.motion_healthy = false;
                        }
                    }
                    cx.notify();
                });
                if apply.is_err() {
                    break;
                }
                cx.background_executor()
                    .timer(Duration::from_millis(100))
                    .await;
            }
        })
    }

    fn start_motion_tick(window: &Window, cx: &mut Context<Self>) -> Task<()> {
        cx.spawn_in(window, async move |this, cx| {
            loop {
                cx.background_executor()
                    .timer(Duration::from_millis(16))
                    .await;
                let apply = this.update_in(cx, |state, _, cx| {
                    let now = state.started.elapsed().as_secs_f64();
                    let dt = now - state.last_motion;
                    state.last_motion = now;
                    let snapshot = state.snapshot.clone();
                    if state.motion_healthy {
                        for (data, motion) in state.slides.iter().zip(state.motion.iter_mut()) {
                            motion.advance(&data.animations, &snapshot, dt);
                        }
                    }
                    // On native errors the last valid Arc and render clock stay
                    // frozen; last_motion still advances to avoid a recovery jump.
                    cx.notify();
                });
                if apply.is_err() {
                    break;
                }
            }
        })
    }

    fn apply_snapshot(&mut self, snapshot: Snapshot, elapsed: f64, persisted: bool) {
        self.snapshot = Arc::new(snapshot);
        for (index, channel) in self.snapshot.channels.iter().enumerate() {
            if index >= self.trends.len() {
                break;
            }
            let values = &mut self.trends[index];
            values.push(channel.value);
            if values.len() > 240 {
                values.drain(..values.len() - 240);
            }
        }
        if persisted {
            self.last_persist = elapsed;
        }
        self.motion_healthy = true;
        self.status.clear();
    }
}

fn database_path() -> Result<PathBuf, String> {
    asodu_gpui::resources::database_path()
}

struct Editor {
    page: Page,
    selected_slide: usize,
    model: Entity<DemoState>,
    focus: FocusHandle,
}

pub fn run() {
    gpui_platform::application()
        .with_assets(AppAssets)
        .run(|cx| {
            gpui_kit::init(cx);
            cx.bind_keys([
                KeyBinding::new("cmd-1", ShowOverview, None),
                KeyBinding::new("cmd-2", ShowSlides, None),
                KeyBinding::new("cmd-3", ShowTrends, None),
                KeyBinding::new("cmd-4", ShowProcessing, None),
                KeyBinding::new("cmd-5", ShowReports, None),
                KeyBinding::new("ctrl-1", ShowOverview, None),
                KeyBinding::new("ctrl-2", ShowSlides, None),
                KeyBinding::new("ctrl-3", ShowTrends, None),
                KeyBinding::new("ctrl-4", ShowProcessing, None),
                KeyBinding::new("ctrl-5", ShowReports, None),
                KeyBinding::new("cmd-right", NextSlide, None),
                KeyBinding::new("cmd-left", PreviousSlide, None),
                KeyBinding::new("ctrl-]", NextSlide, None),
                KeyBinding::new("ctrl-[", PreviousSlide, None),
            ]);
            cx.on_window_closed(|cx, _| cx.quit()).detach();
            let bounds = Bounds::centered(
                None,
                size(px(theme::WINDOW_WIDTH), px(theme::WINDOW_HEIGHT)),
                cx,
            );
            gpui_kit::open_window(build_window_options(bounds), cx, |window, cx| {
                window.set_window_title("ASODU Port — native GPUI demo");
                let model = cx.new(|cx| DemoState::new(window, cx));
                cx.new(|cx| create_editor(window, cx, model))
            })
            .detach_and_log_err(cx);
            cx.activate(true);
        });
}

fn build_window_options(bounds: Bounds<Pixels>) -> WindowOptions {
    WindowOptions {
        window_background: if cfg!(target_os = "macos") {
            WindowBackgroundAppearance::Blurred
        } else if cfg!(target_os = "windows") {
            WindowBackgroundAppearance::MicaBackdrop
        } else {
            WindowBackgroundAppearance::Opaque
        },
        window_bounds: Some(WindowBounds::Windowed(bounds)),
        window_min_size: Some(size(
            px(theme::MIN_WINDOW_WIDTH),
            px(theme::MIN_WINDOW_HEIGHT),
        )),
        titlebar: Some(TitlebarOptions {
            traffic_light_position: Some(point(px(12.0), px(17.0))),
            ..TitleBar::title_bar_options()
        }),
        window_decorations: Some(WindowDecorations::Client),
        ..TitleBar::window_options()
    }
}

fn create_editor(
    window: &mut Window,
    cx: &mut Context<Editor>,
    model: Entity<DemoState>,
) -> Editor {
    cx.observe_window_appearance(window, |_, _, cx| cx.notify())
        .detach();
    cx.observe(&model, |_, _, cx| cx.notify()).detach();
    let focus = cx.focus_handle();
    focus.focus(window, cx);
    let editor = Editor {
        page: Page::Overview,
        selected_slide: 0,
        model,
        focus,
    };
    editor.update_window_title(window);
    editor
}

fn row() -> Div {
    div().flex().items_center().gap_3()
}

fn col() -> Div {
    div().flex().flex_col().gap_3()
}

fn icon(name: &str) -> Svg {
    svg()
        .path(format!("icons/{name}.svg"))
        .size(px(theme::ICON_SIZE))
        .flex_shrink_0()
}

fn label(text: impl Into<SharedString>) -> Div {
    div()
        .text_size(px(theme::FONT_SIZE_MD))
        .font_weight(FontWeight::LIGHT)
        .child(text.into())
}

fn note(theme: &Theme, text: impl Into<SharedString>) -> Div {
    div()
        .text_size(px(theme::FONT_SIZE_XS))
        .text_color(theme.muted)
        .child(text.into())
}

fn card(theme: &Theme) -> Div {
    div()
        .rounded(px(theme::CARD_RADIUS))
        .border_1()
        .border_color(theme.line)
        .bg(theme.panel)
}

fn cell(text: impl Into<SharedString>, width: f32) -> Div {
    div()
        .w(px(width))
        .flex_shrink_0()
        .text_size(px(theme::FONT_SIZE_MD))
        .child(text.into())
}

fn is_dark_mode(window: &Window) -> bool {
    matches!(
        window.appearance(),
        WindowAppearance::Dark | WindowAppearance::VibrantDark
    )
}

impl Editor {
    fn update_window_title(&self, window: &mut Window) {
        let title = if self.page == Page::Slides {
            format!(
                "ASODU Port — {} — MEL_{:02}",
                self.page.title(),
                self.selected_slide + 1
            )
        } else {
            format!("ASODU Port — {}", self.page.title())
        };
        window.set_window_title(&title);
    }

    fn set_page(&mut self, page: Page, window: &mut Window, cx: &mut Context<Self>) {
        self.page = page;
        self.focus.focus(window, cx);
        self.update_window_title(window);
        cx.on_next_frame(window, |editor, window, cx| {
            // Buttons can take focus while the new page is being constructed.
            editor.focus.focus(window, cx);
            editor.update_window_title(window);
            cx.notify();
        });
        cx.notify();
    }

    fn step_slide(&mut self, forward: bool, window: &mut Window, cx: &mut Context<Self>) {
        let count = self.model.read(cx).slides.len();
        if count == 0 {
            return;
        }
        self.selected_slide = if forward {
            (self.selected_slide + 1) % count
        } else {
            (self.selected_slide + count - 1) % count
        };
        self.set_page(Page::Slides, window, cx);
    }

    fn header(&self, theme: &Theme) -> TitleBar {
        TitleBar::new()
            .h(px(theme::HEADER_HEIGHT))
            .bg(theme.rail)
            .border_color(theme.line)
            .text_color(theme.ink)
            .child(
                row()
                    .gap_2()
                    .child(img(APP_ICON).size(px(theme::APP_ICON_SIZE)).flex_shrink_0())
                    .child(label("ASODU Port").text_size(px(theme::FONT_SIZE_LG))),
            )
            .child(note(theme, "Rust + GPUI  ·  C++20 processing runtime").pr_4())
    }

    fn sidebar(&self, theme: &Theme, cx: &mut Context<Self>) -> Div {
        let mut rail = col()
            .gap_1()
            .w(px(theme::SIDEBAR_WIDTH))
            .flex_shrink_0()
            .h_full()
            .bg(theme.rail)
            .p_3()
            .border_r_1()
            .border_color(theme.line);
        for (page, name, symbol) in [
            (Page::Overview, "Overview", "layout-dashboard"),
            (Page::Slides, "Color slides", "layers"),
            (Page::Trends, "Trends", "terminal"),
            (Page::Processing, "Processing", "box"),
            (Page::Reports, "Shift reports", "layers"),
        ] {
            let active = self.page == page;
            rail = rail.child(
                row()
                    .id(name)
                    .rounded(px(10.0))
                    .px_3()
                    .py_2()
                    .cursor_pointer()
                    .when(active, |style| {
                        style.bg(theme.highlight).font_weight(FontWeight::MEDIUM)
                    })
                    .when(!active, |style| style.hover(|style| style.bg(theme.line)))
                    .child(icon(symbol).text_color(theme.blue))
                    .child(name)
                    .on_click(cx.listener(move |editor, _, window, cx| {
                        editor.set_page(page, window, cx);
                    })),
            );
        }
        rail.child(div().flex_1())
            .child(note(theme, "Cmd/Ctrl 1–5 · pages").px_2())
            .child(note(theme, "Slides: Cmd arrows / Ctrl ] [").px_2())
            .child(note(theme, "Live tag-driven vector motion").px_2())
            .child(note(theme, "G10 tick: 0.5 s").px_2())
            .child(note(theme, "SQLite schema v3").px_2().mb_2())
    }

    fn overview(
        &self,
        theme: &Theme,
        snapshot: &Arc<Snapshot>,
        slides: &SlideList,
        motion: &[SlideMotionState],
        time: f64,
        cx: &mut Context<Self>,
    ) -> Div {
        let analog = snapshot
            .channels
            .iter()
            .filter(|channel| !channel.discrete)
            .count();
        let measured = snapshot
            .reports
            .iter()
            .filter(|report| report.sample_count > 0)
            .count();
        let page = col()
            .gap_4()
            .child(page_title(
                theme,
                "ASODU dispatch demo",
                &snapshot.shift_label,
            ))
            .child(
                row()
                    .child(metric(
                        theme,
                        "Channels",
                        snapshot.channels.len().to_string(),
                    ))
                    .child(metric(theme, "Analog tags", analog.to_string()))
                    .child(metric(
                        theme,
                        "Computed reports",
                        snapshot.computed.len().to_string(),
                    ))
                    .child(metric(theme, "Measured shifts", measured.to_string())),
            )
            .child(label("Five native color vector slides").mt_2());
        let mut grid = div().flex().flex_wrap().gap_4();
        for (index, data) in slides.iter().enumerate() {
            let data = data.clone();
            let snapshot = snapshot.clone();
            let motion_state = motion
                .get(index)
                .cloned()
                .unwrap_or_else(|| SlideMotionState::new(&data.animations));
            grid = grid.child(
                div()
                    .id(("overview-slide", index))
                    .w(px(360.0))
                    .cursor_pointer()
                    .child(card(theme).p_3().child(
                        col().child(label(format!("MEL_{:02}", index + 1))).child(
                            div().h(px(230.0)).mt_2().child(slide_view(
                                data,
                                snapshot,
                                motion_state,
                                time,
                                false,
                                *theme,
                            )),
                        ),
                    ))
                    .on_click(cx.listener(move |editor, _, window, cx| {
                        editor.selected_slide = index;
                        editor.set_page(Page::Slides, window, cx);
                    })),
            );
        }
        page.child(grid)
    }

    fn slides_page(
        &self,
        theme: &Theme,
        snapshot: &Arc<Snapshot>,
        slides: &SlideList,
        motion: &[SlideMotionState],
        time: f64,
        cx: &mut Context<Self>,
    ) -> Div {
        let mut page = col().gap_3().child(page_title(
            theme,
            "Color vector slides",
            "Live G11 + tag-driven motion · old-paper #F2E8D5",
        ));
        let mut buttons = row().gap_2().flex_wrap();
        for index in 0..slides.len() {
            buttons = buttons.child(
                Button::new(("slide-select", index))
                    .label(format!("MEL_{:02}", index + 1))
                    .on_click(cx.listener(move |editor, _, window, cx| {
                        editor.selected_slide = index;
                        editor.set_page(Page::Slides, window, cx);
                    })),
            );
        }
        page = page.child(buttons);
        if let Some(data) = slides.get(self.selected_slide) {
            let motion_state = motion
                .get(self.selected_slide)
                .cloned()
                .unwrap_or_else(|| SlideMotionState::new(&data.animations));
            page = page
                .child(
                    row()
                        .child(label(format!("MEL_{:02}", self.selected_slide + 1)))
                        .child(note(
                            theme,
                            format!(
                                "mapped {} · unmapped {} · invalid {}",
                                data.mapping.mapped, data.mapping.unmapped, data.mapping.invalid
                            ),
                        )),
                )
                .child(card(theme).p_2().child(div().h(px(540.0)).child(slide_view(
                    data.clone(),
                    snapshot.clone(),
                    motion_state,
                    time,
                    true,
                    *theme,
                ))))
                .child(channel_strip(theme, snapshot));
        }
        page
    }

    fn trends_page(&self, theme: &Theme, snapshot: &Arc<Snapshot>, trends: &[Vec<f64>]) -> Div {
        let page = col().gap_4().child(page_title(
            theme,
            "Live engineering trends",
            "G8 scaled values · 240 samples",
        ));
        let mut grid = div().flex().flex_wrap().gap_4();
        for (index, channel) in snapshot
            .channels
            .iter()
            .filter(|channel| !channel.discrete)
            .enumerate()
        {
            let values = Arc::new(trends.get(index).cloned().unwrap_or_default());
            grid = grid.child(
                card(theme).w(px(360.0)).p_4().child(
                    col()
                        .child(
                            row()
                                .justify_between()
                                .child(label(format!("{} · {}", channel.code, channel.name)))
                                .child(note(theme, format!("{:.3}", channel.value))),
                        )
                        .child(note(
                            theme,
                            format!("active limits {}", active_limits_text(channel, 2)),
                        ))
                        .child(div().h(px(160.0)).mt_2().child(trend_view(
                            values,
                            channel.clone(),
                            *theme,
                        ))),
                ),
            );
        }
        page.child(grid)
    }

    fn processing_page(&self, theme: &Theme, snapshot: &Arc<Snapshot>) -> Div {
        let mut page = col()
            .gap_3()
            .child(page_title(
                theme,
                "G8 processing and setpoints",
                &snapshot.shift_label,
            ))
            .child(table_header(
                theme,
                &[
                    ("TAG", 80.0),
                    ("NAME", 210.0),
                    ("RAW", 105.0),
                    ("FILTERED", 105.0),
                    ("VALUE", 105.0),
                    ("ACTIVE LIMITS", 160.0),
                    ("STATE", 130.0),
                ],
            ));
        for channel in &snapshot.channels {
            page = page.child(processing_row(theme, channel));
        }
        page.child(note(
            theme,
            "NULL active limits are unset. Legacy zero/configuration flags remain separate audit data.",
        ))
    }

    fn reports_page(&self, theme: &Theme, snapshot: &Arc<Snapshot>) -> Div {
        let mut page = col()
            .gap_3()
            .child(page_title(
                theme,
                "G10 computed values and shift reports",
                &snapshot.shift_label,
            ))
            .child(label("Live accumulation"))
            .child(table_header(
                theme,
                &[
                    ("REPORT", 90.0),
                    ("BASE", 90.0),
                    ("MODE", 80.0),
                    ("VALUE", 140.0),
                    ("SAMPLES", 100.0),
                    ("ARCHIVE CONFIG", 130.0),
                ],
            ));
        for value in &snapshot.computed {
            let mode = match value.mode {
                ComputedMode::Average => "average",
                ComputedMode::Integral => "integral",
            };
            page = page.child(table_row(
                theme,
                vec![
                    (value.report_code.clone(), 90.0),
                    (value.base_tag_code.clone(), 90.0),
                    (mode.to_string(), 80.0),
                    (format!("{:.5}", value.value), 140.0),
                    (value.sample_count.to_string(), 100.0),
                    (
                        if value.archive_enabled { "yes" } else { "no" }.to_string(),
                        130.0,
                    ),
                ],
                !value.valid,
            ));
        }
        page = page
            .child(note(
                theme,
                "ARCHIVE CONFIG is imported G10 metadata only; computed/C5 archive writing is not implemented yet.",
            ))
            .child(label("Finalized and imported reports").mt_3())
            .child(table_header(
                theme,
                &[
                    ("REPORT", 90.0),
                    ("DATE", 150.0),
                    ("SHIFT", 70.0),
                    ("VALUE", 140.0),
                    ("SAMPLES", 100.0),
                    ("PERIOD START", 190.0),
                ],
            ));
        for report in &snapshot.reports {
            page = page.child(table_row(
                theme,
                vec![
                    (report.report_code.clone(), 90.0),
                    (
                        format!("{:04}-{:02}-{:02}", report.year, report.month, report.day),
                        150.0,
                    ),
                    (report.shift.to_string(), 70.0),
                    (format!("{:.5}", report.value), 140.0),
                    (report.sample_count.to_string(), 100.0),
                    (report.period_start.to_string(), 190.0),
                ],
                false,
            ));
        }
        page.child(note(
            theme,
            "sample_count = 0 identifies imported C6 history with an unknown counter.",
        ))
    }
}

impl Render for Editor {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        let theme = Theme::new(is_dark_mode(window));
        let (snapshot, slides, motion, trends, status, time) = {
            let state = self.model.read(cx);
            (
                state.snapshot.clone(),
                state.slides.clone(),
                state.motion.clone(),
                state.trends.clone(),
                state.status.clone(),
                state.started.elapsed().as_secs_f64(),
            )
        };
        let body = match self.page {
            Page::Overview => self.overview(&theme, &snapshot, &slides, &motion, time, cx),
            Page::Slides => self.slides_page(&theme, &snapshot, &slides, &motion, time, cx),
            Page::Trends => self.trends_page(&theme, &snapshot, &trends),
            Page::Processing => self.processing_page(&theme, &snapshot),
            Page::Reports => self.reports_page(&theme, &snapshot),
        };
        let body = if status.is_empty() {
            body
        } else {
            body.child(note(&theme, status).text_color(theme.error))
        };
        col()
            .gap_0()
            .track_focus(&self.focus)
            .on_action(cx.listener(|editor, _: &ShowOverview, window, cx| {
                editor.set_page(Page::Overview, window, cx);
            }))
            .on_action(cx.listener(|editor, _: &ShowSlides, window, cx| {
                editor.set_page(Page::Slides, window, cx);
            }))
            .on_action(cx.listener(|editor, _: &ShowTrends, window, cx| {
                editor.set_page(Page::Trends, window, cx);
            }))
            .on_action(cx.listener(|editor, _: &ShowProcessing, window, cx| {
                editor.set_page(Page::Processing, window, cx);
            }))
            .on_action(cx.listener(|editor, _: &ShowReports, window, cx| {
                editor.set_page(Page::Reports, window, cx);
            }))
            .on_action(cx.listener(|editor, _: &NextSlide, window, cx| {
                editor.step_slide(true, window, cx);
            }))
            .on_action(cx.listener(|editor, _: &PreviousSlide, window, cx| {
                editor.step_slide(false, window, cx);
            }))
            .size_full()
            .font_family(theme::SYSTEM_FONT)
            .text_color(theme.ink)
            .text_size(px(theme::FONT_SIZE_MD))
            .child(self.header(&theme))
            .child(
                div()
                    .flex()
                    .flex_1()
                    .min_h_0()
                    .child(self.sidebar(&theme, cx))
                    .child(
                        div()
                            .id("asodu-page-scroll")
                            .flex_1()
                            .min_w_0()
                            .h_full()
                            .overflow_y_scroll()
                            .bg(theme.base)
                            .child(body.p_6()),
                    ),
            )
    }
}

fn page_title(theme: &Theme, title: &str, subtitle: &str) -> Div {
    row()
        .justify_between()
        .child(
            div()
                .text_size(px(theme::FONT_SIZE_XXL))
                .font_weight(FontWeight::LIGHT)
                .child(title.to_string()),
        )
        .child(note(theme, subtitle.to_string()))
}

fn metric(theme: &Theme, title: &str, value: String) -> Div {
    card(theme).flex_1().p_4().child(note(theme, title)).child(
        div()
            .mt_2()
            .text_size(px(theme::FONT_SIZE_XL))
            .font_weight(FontWeight::LIGHT)
            .child(value),
    )
}

fn channel_strip(theme: &Theme, snapshot: &Snapshot) -> Div {
    // Equal flex tracks and fixed height keep every card stationary when live
    // digits, alarm colors, or the vertical scrollbar change. No wrapping.
    let mut strip = row().w_full().gap_2();
    for channel in &snapshot.channels {
        let value = if channel.discrete {
            if channel.value > 0.5 {
                "ON".to_string()
            } else {
                "OFF".to_string()
            }
        } else {
            format!("{:.3}", channel.value)
        };
        strip = strip.child(
            card(theme)
                .flex_1()
                .min_w_0()
                .h(px(64.0))
                .border_color(if channel.alarm {
                    theme.error
                } else {
                    theme.success
                })
                .px_2()
                .py_2()
                .child(
                    col()
                        .w_full()
                        .min_w_0()
                        .items_center()
                        .gap_1()
                        .child(
                            label(channel.code.clone())
                                .w_full()
                                .text_center()
                                .truncate(),
                        )
                        .child(
                            div()
                                .w_full()
                                .min_w_0()
                                .h(px(20.0))
                                .text_size(px(theme::FONT_SIZE_MD))
                                .font_weight(FontWeight::NORMAL)
                                .text_color(theme.muted)
                                .text_center()
                                .truncate()
                                .child(value),
                        ),
                ),
        );
    }
    strip
}

fn table_header(theme: &Theme, columns: &[(&str, f32)]) -> Div {
    let mut row = row()
        .gap_0()
        .p_2()
        .border_b_1()
        .border_color(theme.line)
        .text_color(theme.muted)
        .text_size(px(theme::FONT_SIZE_MD))
        .font_weight(FontWeight::LIGHT);
    for (name, width) in columns {
        row = row.child(cell(*name, *width));
    }
    row
}

fn table_row(theme: &Theme, values: Vec<(String, f32)>, warning: bool) -> Div {
    let mut row = row()
        .gap_0()
        .p_2()
        .border_b_1()
        .border_color(theme.line)
        .font_family(theme.mono_font())
        .when(warning, |style| style.text_color(theme.warning));
    for (value, width) in values {
        row = row.child(cell(value, width));
    }
    row
}

fn processing_row(theme: &Theme, channel: &ChannelView) -> Div {
    let state = if !channel.alarms.processing_valid {
        "ERROR".to_string()
    } else if channel.alarm {
        format!(
            "ALARM {}{}{}",
            if channel.alarms.validity { "V" } else { "" },
            if channel.alarms.regulation { "R" } else { "" },
            if channel.alarms.rate { "T" } else { "" }
        )
    } else {
        "OK".to_string()
    };
    let value = if channel.discrete {
        if channel.value > 0.5 {
            "ON".to_string()
        } else {
            "OFF".to_string()
        }
    } else {
        format!("{:.3}", channel.value)
    };
    let limits = if channel.discrete {
        "-".to_string()
    } else {
        active_limits_text(channel, 1)
    };
    table_row(
        theme,
        vec![
            (channel.code.clone(), 80.0),
            (channel.name.clone(), 210.0),
            (format!("{:.3}", channel.raw_value), 105.0),
            (format!("{:.3}", channel.filtered_value), 105.0),
            (value, 105.0),
            (limits, 160.0),
            (state, 130.0),
        ],
        channel.alarm,
    )
}
