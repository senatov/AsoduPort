use serde::Deserialize;
use std::fs;
use std::path::{Path, PathBuf};

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Slide {
    pub format: String,
    pub width: i32,
    pub height: i32,
    pub lines: Vec<Line>,
    pub polygons: Vec<Polygon>,
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Line {
    pub x0: i32,
    pub y0: i32,
    pub x1: i32,
    pub y1: i32,
    pub color: i32,
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Polygon {
    pub color: i32,
    pub points: Vec<[i32; 2]>,
}

impl Slide {
    pub fn validate(&self) -> Result<(), String> {
        if self.format != "asodu-vector-1" {
            return Err(format!("unsupported slide format: {}", self.format));
        }
        if self.width <= 0 || self.height <= 0 {
            return Err("slide dimensions must be positive".into());
        }
        if self.lines.is_empty() && self.polygons.is_empty() {
            return Err("slide has no vector geometry".into());
        }
        if self.polygons.iter().any(|polygon| polygon.points.len() < 2) {
            return Err("slide polygon has fewer than two points".into());
        }
        if self
            .lines
            .iter()
            .any(|line| !(0..=255).contains(&line.color))
            || self
                .polygons
                .iter()
                .any(|polygon| !(0..=255).contains(&polygon.color))
        {
            return Err("slide color is outside the range 0..255".into());
        }
        Ok(())
    }
}

pub fn slides_dir() -> PathBuf {
    crate::resources::data_dir().join("slides")
}

pub fn load_slides(directory: &Path) -> Result<Vec<Slide>, String> {
    let mut slides = Vec::with_capacity(5);
    for index in 1..=5 {
        let path = directory.join(format!("mel_{index:02}.json"));
        let text = fs::read_to_string(&path)
            .map_err(|error| format!("cannot read {}: {error}", path.display()))?;
        let slide: Slide = serde_json::from_str(&text)
            .map_err(|error| format!("cannot parse {}: {error}", path.display()))?;
        slide
            .validate()
            .map_err(|error| format!("{}: {error}", path.display()))?;
        slides.push(slide);
    }
    Ok(slides)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn loads_all_canonical_vector_slides() {
        let slides = load_slides(&slides_dir()).expect("canonical slides");
        let expected = [
            (572, 414, 1047, 215),
            (572, 414, 1002, 212),
            (572, 414, 802, 236),
            (572, 430, 1311, 435),
            (572, 414, 792, 253),
        ];
        assert_eq!(slides.len(), expected.len());
        for (slide, (width, height, lines, polygons)) in slides.iter().zip(expected) {
            assert_eq!((slide.width, slide.height), (width, height));
            assert_eq!(slide.lines.len(), lines);
            assert_eq!(slide.polygons.len(), polygons);
        }
    }

    #[test]
    fn rejects_invalid_format_and_trailing_json() {
        let wrong: Slide = serde_json::from_str(
            r#"{"format":"wrong","width":10,"height":10,"lines":[],"polygons":[]}"#,
        )
        .expect("structurally valid JSON");
        assert!(wrong.validate().is_err());
        let trailing = format!(
            "{} trailing",
            r#"{"format":"asodu-vector-1","width":10,"height":10,"lines":[],"polygons":[]}"#
        );
        assert!(serde_json::from_str::<Slide>(&trailing).is_err());
    }

    #[test]
    fn rejects_colors_outside_the_vector_contract() {
        let slide: Slide = serde_json::from_str(
            r#"{"format":"asodu-vector-1","width":10,"height":10,"lines":[{"x0":0,"y0":0,"x1":1,"y1":1,"color":256}],"polygons":[]}"#,
        )
        .expect("structurally valid JSON");
        assert!(slide.validate().is_err());
    }
}
