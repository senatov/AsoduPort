//! sld2svg — convert legacy AutoCAD Slide (level 2) files to modern vectors.
//!
//! The converter reads the original SLD records and writes both SVG and the
//! versioned `asodu-vector-1` JSON representation used by the native C++
//! runtime. It uses only the Rust standard library and is built by the common
//! CMake target `sld-svg`.

use std::env;
use std::fs;

struct Line {
    x0: i32,
    y0: i32,
    x1: i32,
    y1: i32,
    color: u8,
}

struct Polygon {
    points: Vec<(i32, i32)>,
    color: u8,
}

struct Slide {
    width: i32,
    height: i32,
    lines: Vec<Line>,
    polys: Vec<Polygon>,
}

struct Reader<'a> {
    b: &'a [u8],
    at: usize,
    big: bool,
}

impl<'a> Reader<'a> {
    fn has(&self, n: usize) -> bool {
        self.at <= self.b.len() && n <= self.b.len() - self.at
    }

    fn octet(&mut self) -> u8 {
        let value = if self.at < self.b.len() {
            self.b[self.at]
        } else {
            0
        };
        self.at += 1;
        value
    }

    fn soffset(&mut self) -> i32 {
        self.octet() as i8 as i32
    }

    fn word(&mut self) -> u16 {
        let a = self.octet() as u16;
        let b = self.octet() as u16;
        if self.big {
            (a << 8) | b
        } else {
            (b << 8) | a
        }
    }

    fn sword(&mut self) -> i32 {
        self.word() as i16 as i32
    }
}

fn parse(data: &[u8]) -> Result<Slide, String> {
    if data.len() < 31 || !data.starts_with(b"AutoCAD Slide\r\n\x1a\x00") {
        return Err("invalid SLD header".to_string());
    }
    if data[17] != 86 || data[18] != 2 {
        return Err("unsupported SLD format level".to_string());
    }
    let big = if data[29] == 0x12 && data[30] == 0x34 {
        true
    } else if data[29] == 0x34 && data[30] == 0x12 {
        false
    } else {
        return Err("invalid SLD endianness marker".to_string());
    };

    let mut head = Reader {
        b: data,
        at: 19,
        big,
    };
    let width = head.word() as i32;
    let height = head.word() as i32;
    if width <= 0 || height <= 0 {
        return Err("invalid SLD dimensions".to_string());
    }

    let mut r = Reader {
        b: &data[31..],
        at: 0,
        big,
    };
    let mut lines = Vec::new();
    let mut polys: Vec<Polygon> = Vec::new();
    let (mut x, mut y, mut color) = (0i32, 0i32, 7u8);
    let mut filling = false;
    let mut poly: Vec<(i32, i32)> = Vec::new();

    while r.has(2) {
        let record = r.word() as i32;
        let kind = record >> 8;
        let low = (record & 255) as u8;
        let near = low as i8 as i32;

        if kind < 0x80 {
            if !r.has(6) {
                return Err("truncated full-line record".to_string());
            }
            let from_y = r.sword();
            let to_x = r.sword();
            let to_y = r.sword();
            x = record;
            y = from_y;
            lines.push(Line {
                x0: x,
                y0: y,
                x1: to_x,
                y1: to_y,
                color,
            });
        } else if kind == 0xFB {
            if !r.has(3) {
                return Err("truncated delta-line record".to_string());
            }
            let from_y = y + r.soffset();
            let to_x = x + r.soffset();
            let to_y = y + r.soffset();
            x += near;
            y = from_y;
            lines.push(Line {
                x0: x,
                y0: y,
                x1: to_x,
                y1: to_y,
                color,
            });
        } else if kind == 0xFE {
            if !r.has(1) {
                return Err("truncated short delta-line record".to_string());
            }
            let to_x = x + near;
            let to_y = y + r.soffset();
            lines.push(Line {
                x0: x,
                y0: y,
                x1: to_x,
                y1: to_y,
                color,
            });
            x = to_x;
            y = to_y;
        } else if kind == 0xFD {
            if !r.has(4) {
                return Err("truncated polygon record".to_string());
            }
            let cx = r.sword();
            let cy = r.sword();
            if cy >= 0 {
                if filling {
                    poly.push((cx, cy));
                }
            } else if filling && !poly.is_empty() {
                polys.push(Polygon {
                    points: std::mem::take(&mut poly),
                    color,
                });
                filling = false;
            } else {
                filling = true;
                poly.clear();
            }
        } else if kind == 0xFF {
            color = low;
        } else if kind == 0xFC {
            break;
        } else if kind != 0xF7 {
            return Err(format!("unknown SLD record kind 0x{kind:02X}"));
        }
    }
    if filling {
        return Err("unterminated polygon".to_string());
    }

    Ok(Slide {
        width,
        height,
        lines,
        polys,
    })
}

const PAPER: (u8, u8, u8) = (242, 232, 213); // #F2E8D5
const INK: (u8, u8, u8) = (70, 55, 40);

// BGI EGA indexes with the original slide() setpalette() remaps:
// BLUE -> LIGHTGREEN, DARKGRAY -> LIGHTGRAY, LIGHTGRAY -> WHITE.
fn bgi_color(idx: u8) -> (u8, u8, u8) {
    match idx {
        0 => (0, 0, 0),
        1 => (85, 255, 85),
        2 => (0, 170, 0),
        3 => (0, 170, 170),
        4 => (170, 0, 0),
        5 => (170, 0, 170),
        6 => (170, 85, 0),
        7 => (255, 255, 255),
        8 => (170, 170, 170),
        9 => (85, 85, 255),
        10 => (85, 255, 85),
        11 => (85, 255, 255),
        12 => (255, 85, 85),
        13 => (255, 85, 255),
        14 => (255, 255, 85),
        15 => (255, 255, 255),
        _ => (200, 200, 200),
    }
}

// Keep the BGI hues but darken white/light neutral ink on old paper.
fn slide_color(idx: u8) -> (u8, u8, u8) {
    match idx {
        7 | 15 => INK,
        1 | 10 => (35, 145, 75),
        8 => (125, 115, 100),
        _ => bgi_color(idx),
    }
}

fn to_svg(slide: &Slide) -> String {
    let w = slide.width;
    let h = slide.height;
    let mut s = String::new();
    s.push_str(&format!(
        "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 {} {}\" width=\"{}\" height=\"{}\">\n",
        w, h, w, h
    ));
    s.push_str(&format!(
        "<rect width=\"{}\" height=\"{}\" fill=\"rgb({},{},{})\"/>\n",
        w, h, PAPER.0, PAPER.1, PAPER.2
    ));
    // Slide Y axis points up; SVG Y points down.
    s.push_str(&format!(
        "<g transform=\"translate(0,{}) scale(1,-1)\">\n",
        h
    ));
    for p in &slide.polys {
        if p.points.len() < 3 {
            continue;
        }
        let (r, g, b) = slide_color(p.color);
        let pts = p
            .points
            .iter()
            .map(|(x, y)| format!("{},{}", x, y))
            .collect::<Vec<_>>()
            .join(" ");
        s.push_str(&format!(
            "<polygon points=\"{}\" fill=\"rgba({},{},{},0.25)\" stroke=\"rgb({},{},{})\" stroke-width=\"1.5\"/>\n",
            pts, r, g, b, r, g, b
        ));
    }
    for l in &slide.lines {
        let (r, g, b) = slide_color(l.color);
        s.push_str(&format!(
            "<line x1=\"{}\" y1=\"{}\" x2=\"{}\" y2=\"{}\" stroke=\"rgb({},{},{})\" stroke-width=\"1.5\"/>\n",
            l.x0, l.y0, l.x1, l.y1, r, g, b
        ));
    }
    s.push_str("</g>\n</svg>\n");
    s
}

fn to_json(slide: &Slide) -> String {
    let mut s = String::new();
    s.push_str("{\n");
    s.push_str("  \"format\": \"asodu-vector-1\",\n");
    s.push_str(&format!("  \"width\": {},\n", slide.width));
    s.push_str(&format!("  \"height\": {},\n", slide.height));
    s.push_str("  \"lines\": [\n");
    for (index, line) in slide.lines.iter().enumerate() {
        s.push_str(&format!(
            "    {{\"x0\":{},\"y0\":{},\"x1\":{},\"y1\":{},\"color\":{}}}",
            line.x0, line.y0, line.x1, line.y1, line.color
        ));
        if index + 1 != slide.lines.len() {
            s.push(',');
        }
        s.push('\n');
    }
    s.push_str("  ],\n");
    s.push_str("  \"polygons\": [\n");
    for (index, polygon) in slide.polys.iter().enumerate() {
        let points = polygon
            .points
            .iter()
            .map(|(x, y)| format!("[{},{}]", x, y))
            .collect::<Vec<_>>()
            .join(",");
        s.push_str(&format!(
            "    {{\"color\":{},\"points\":[{}]}}",
            polygon.color, points
        ));
        if index + 1 != slide.polys.len() {
            s.push(',');
        }
        s.push('\n');
    }
    s.push_str("  ]\n");
    s.push_str("}\n");
    s
}

fn run() -> Result<(), String> {
    let args: Vec<String> = env::args().collect();
    if args.len() != 3 && args.len() != 4 {
        return Err("usage: sld2svg <input.sld> <output.svg> [output.json]".to_string());
    }
    let data = fs::read(&args[1]).map_err(|error| format!("read {}: {error}", args[1]))?;
    let slide = parse(&data)?;
    fs::write(&args[2], to_svg(&slide)).map_err(|error| format!("write {}: {error}", args[2]))?;
    if args.len() == 4 {
        fs::write(&args[3], to_json(&slide))
            .map_err(|error| format!("write {}: {error}", args[3]))?;
    }
    eprintln!(
        "{}: {} lines, {} polygons -> {}{}",
        args[1],
        slide.lines.len(),
        slide.polys.len(),
        args[2],
        if args.len() == 4 {
            format!(" and {}", args[3])
        } else {
            String::new()
        }
    );
    Ok(())
}

fn main() {
    if let Err(error) = run() {
        eprintln!("sld2svg: {error}");
        std::process::exit(1);
    }
}

#[cfg(test)]
mod tests {
    use super::parse;

    #[test]
    fn rejects_an_invalid_header_without_panicking() {
        let error = parse(b"not an sld").err().unwrap();
        assert_eq!(error, "invalid SLD header");
    }

    #[test]
    fn rejects_an_unsupported_level_before_reading_records() {
        let mut data = vec![0_u8; 31];
        data[..17].copy_from_slice(b"AutoCAD Slide\r\n\x1a\x00");
        data[17] = 1;
        data[18] = 2;
        let error = parse(&data).err().unwrap();
        assert_eq!(error, "unsupported SLD format level");
    }
}
