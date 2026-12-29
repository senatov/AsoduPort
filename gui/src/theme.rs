use gpui::{Rgba, rgb, rgba};

pub const WINDOW_WIDTH: f32 = 1440.0;
pub const WINDOW_HEIGHT: f32 = 900.0;
pub const MIN_WINDOW_WIDTH: f32 = 1024.0;
pub const MIN_WINDOW_HEIGHT: f32 = 700.0;
pub const SIDEBAR_WIDTH: f32 = 208.0;
pub const HEADER_HEIGHT: f32 = 48.0;
pub const CARD_RADIUS: f32 = 15.0;
pub const ICON_SIZE: f32 = 18.0;
pub const APP_ICON_SIZE: f32 = 34.0;
pub const FONT_SIZE_XS: f32 = 12.0;
pub const FONT_SIZE_MD: f32 = 14.0;
pub const FONT_SIZE_LG: f32 = 16.0;
pub const FONT_SIZE_XL: f32 = 22.0;
pub const FONT_SIZE_XXL: f32 = 24.0;

// GPUI resolves this alias to the native UI font on macOS, Windows and Linux.
pub const SYSTEM_FONT: &str = ".SystemUIFont";

#[derive(Clone, Copy)]
pub struct Theme {
    pub ink: Rgba,
    pub muted: Rgba,
    pub line: Rgba,
    pub panel: Rgba,
    pub base: Rgba,
    pub rail: Rgba,
    pub blue: Rgba,
    pub highlight: Rgba,
    pub error: Rgba,
    pub success: Rgba,
    pub warning: Rgba,
    pub paper: Rgba,
    pub paper_panel: Rgba,
}

impl Theme {
    pub fn new(dark: bool) -> Self {
        let shade = |light: u32, dark_color: u32| {
            if dark { rgba(dark_color) } else { rgba(light) }
        };
        Self {
            ink: shade(0x1c1c1eff, 0xf5f5f7ff),
            muted: shade(0x62626aff, 0xbfbfc6ff),
            line: shade(0x39394020, 0xffffff22),
            panel: shade(0xffffffff, 0x303033ff),
            base: shade(0xf5f5f7ff, 0x1c1c1eff),
            rail: shade(0xe4e9f1b5, 0x242530bb),
            blue: shade(0x0065d6ff, 0x62acffff),
            highlight: shade(0x007aff1c, 0x459fff33),
            error: shade(0xae4200ff, 0xffb56bff),
            success: rgb(0x25b36c),
            warning: rgb(0xf4a21a),
            // The historic slide surface remains old paper in both appearances.
            paper: rgb(0xf2e8d5),
            paper_panel: rgb(0xebdec4),
        }
    }

    pub fn mono_font(&self) -> &'static str {
        if cfg!(target_os = "macos") {
            "Menlo"
        } else if cfg!(windows) {
            "Consolas"
        } else {
            "monospace"
        }
    }
}
