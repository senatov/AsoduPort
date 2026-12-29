use crate::ffi::Snapshot;
use crate::slides::Slide;
use serde::Deserialize;
use std::f64::consts::PI;
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::Arc;

const FORMAT: &str = "asodu-animations-1";
const CHANNEL_CODES: [&str; 9] = [
    "T-101", "P-101", "F-101", "L-101", "V-101", "X-101", "M-101", "M-102", "AL-01",
];
const DISCRETE_CODES: [&str; 3] = ["M-101", "M-102", "AL-01"];

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
struct AnimationLibrary {
    format: String,
    slides: Vec<SlideAnimations>,
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct SlideAnimations {
    pub slide: String,
    #[serde(default)]
    pub flows: Vec<FlowPath>,
    #[serde(default)]
    pub levels: Vec<LevelRegion>,
    #[serde(default)]
    pub rotors: Vec<Rotor>,
    #[serde(default)]
    pub bubbles: Vec<BubbleField>,
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct FlowPath {
    pub channel: String,
    pub gate: Option<String>,
    pub points: Vec<[f32; 2]>,
    pub speed: f32,
    pub particles: usize,
    pub phase: f32,
    pub range: [f64; 2],
}

impl FlowPath {
    pub fn length(&self) -> f32 {
        self.points
            .windows(2)
            .map(|pair| {
                let dx = pair[1][0] - pair[0][0];
                let dy = pair[1][1] - pair[0][1];
                dx.hypot(dy)
            })
            .sum()
    }

    pub fn point_at_distance(&self, distance: f32) -> [f32; 2] {
        let mut remaining = distance;
        for pair in self.points.windows(2) {
            let start = pair[0];
            let end = pair[1];
            let dx = end[0] - start[0];
            let dy = end[1] - start[1];
            let length = dx.hypot(dy);
            if length > 0.0 && remaining <= length {
                let fraction = remaining / length;
                return [start[0] + dx * fraction, start[1] + dy * fraction];
            }
            remaining -= length;
        }
        self.points
            .last()
            .map(|point| [point[0], point[1]])
            .unwrap_or([0.0, 0.0])
    }
}

#[derive(Clone, Copy, Debug, Default, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum LevelShape {
    #[default]
    Rectangle,
    HorizontalCapsule,
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct LevelRegion {
    pub channel: String,
    // x, y, width, height in lower-left-based slide coordinates.
    pub rect: [i32; 4],
    pub range: [f64; 2],
    #[serde(default)]
    pub shape: LevelShape,
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Vibration {
    pub channel: String,
    pub range: [f64; 2],
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Rotor {
    pub channel: String,
    pub gate: Option<String>,
    pub center: [i32; 2],
    pub radius: f32,
    pub blades: usize,
    pub speed: f32,
    pub phase: f32,
    pub vibration: Option<Vibration>,
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct BubbleField {
    pub channel: String,
    pub gate: Option<String>,
    // x, y, width, height in lower-left-based slide coordinates.
    pub rect: [i32; 4],
    pub count: usize,
    pub speed: f32,
    pub radius: f32,
    pub phase: f32,
    pub range: [f64; 2],
}

#[derive(Clone, Debug)]
pub struct SlideMotionState {
    pub flow_phases: Vec<f64>,
    pub rotor_phases: Vec<f64>,
    pub bubble_phases: Vec<f64>,
    render_clock: f64,
    render_snapshot: Option<Arc<Snapshot>>,
}

impl SlideMotionState {
    pub fn new(animations: &SlideAnimations) -> Self {
        Self {
            flow_phases: vec![0.0; animations.flows.len()],
            rotor_phases: vec![0.0; animations.rotors.len()],
            bubble_phases: vec![0.0; animations.bubbles.len()],
            render_clock: 0.0,
            render_snapshot: None,
        }
    }

    pub fn render_snapshot<'a>(&'a self, current: &'a Snapshot) -> &'a Snapshot {
        self.render_snapshot.as_deref().unwrap_or(current)
    }

    pub fn render_clock(&self) -> f64 {
        self.render_clock
    }

    pub fn advance(&mut self, animations: &SlideAnimations, snapshot: &Arc<Snapshot>, dt: f64) {
        if !dt.is_finite() || dt <= 0.0 {
            return;
        }
        let allowed = motion_allowed(snapshot);
        if allowed || self.render_snapshot.is_none() {
            // All slides share the same snapshot allocation; cloning this Arc
            // does not copy channels or report history during render ticks.
            self.render_snapshot = Some(snapshot.clone());
        }
        if allowed {
            self.render_clock += dt;
        }
        for (index, flow) in animations.flows.iter().enumerate() {
            let activity = if allowed && gate_open(snapshot, flow.gate.as_deref()) {
                channel_fraction(snapshot, &flow.channel, flow.range).unwrap_or(0.0) as f64
            } else {
                0.0
            };
            let length = flow.length() as f64;
            if length > 0.0 {
                self.flow_phases[index] =
                    (self.flow_phases[index] + dt * flow.speed as f64 * activity) % length;
            }
        }
        for (index, rotor) in animations.rotors.iter().enumerate() {
            let running = discrete_on(snapshot, &rotor.channel).unwrap_or(false);
            let rate = if allowed && running && gate_open(snapshot, rotor.gate.as_deref()) {
                rotor.speed as f64
            } else {
                0.0
            };
            self.rotor_phases[index] = (self.rotor_phases[index] + dt * rate) % (2.0 * PI);
        }
        for (index, field) in animations.bubbles.iter().enumerate() {
            let activity = if allowed && gate_open(snapshot, field.gate.as_deref()) {
                channel_fraction(snapshot, &field.channel, field.range).unwrap_or(0.0) as f64
            } else {
                0.0
            };
            self.bubble_phases[index] += dt * field.speed as f64 * activity;
        }
    }
}

pub fn animations_path() -> PathBuf {
    crate::resources::data_dir().join("animations.json")
}

pub fn load_animations(slides: &[Slide]) -> Result<Vec<SlideAnimations>, String> {
    load_animations_from(&animations_path(), slides)
}

pub fn load_animations_from(path: &Path, slides: &[Slide]) -> Result<Vec<SlideAnimations>, String> {
    let text = fs::read_to_string(path)
        .map_err(|error| format!("cannot read {}: {error}", path.display()))?;
    let library: AnimationLibrary = serde_json::from_str(&text)
        .map_err(|error| format!("cannot parse {}: {error}", path.display()))?;
    validate_library(&library, slides).map_err(|error| format!("{}: {error}", path.display()))?;
    Ok(library.slides)
}

fn validate_library(library: &AnimationLibrary, slides: &[Slide]) -> Result<(), String> {
    if library.format != FORMAT {
        return Err(format!("unsupported animation format: {}", library.format));
    }
    if library.slides.len() != slides.len() {
        return Err("animation/slide count mismatch".into());
    }
    for (index, (animations, slide)) in library.slides.iter().zip(slides).enumerate() {
        let expected_name = format!("mel_{:02}.json", index + 1);
        if animations.slide != expected_name {
            return Err(format!(
                "animation slide {} does not match {expected_name}",
                animations.slide
            ));
        }
        animations.validate(slide)?;
    }
    Ok(())
}

impl SlideAnimations {
    fn validate(&self, slide: &Slide) -> Result<(), String> {
        for flow in &self.flows {
            validate_channel(&flow.channel)?;
            validate_gate(flow.gate.as_deref())?;
            validate_range(flow.range)?;
            if flow.points.len() < 2 || flow.length() <= 0.0 {
                return Err(format!("{} has an empty flow path", self.slide));
            }
            if !flow.speed.is_finite()
                || flow.speed <= 0.0
                || !flow.phase.is_finite()
                || !(1..=64).contains(&flow.particles)
            {
                return Err(format!("{} has invalid flow dynamics", self.slide));
            }
            for point in &flow.points {
                validate_flow_point(*point, slide, &self.slide)?;
            }
        }
        for level in &self.levels {
            validate_channel(&level.channel)?;
            validate_range(level.range)?;
            validate_rect(level.rect, slide, &self.slide)?;
            if matches!(level.shape, LevelShape::HorizontalCapsule) && level.rect[2] < level.rect[3]
            {
                return Err(format!("{} has an invalid capsule level", self.slide));
            }
        }
        for rotor in &self.rotors {
            validate_discrete(&rotor.channel)?;
            validate_gate(rotor.gate.as_deref())?;
            validate_point(rotor.center, slide, &self.slide)?;
            if !rotor.radius.is_finite()
                || rotor.radius <= 0.0
                || !rotor.speed.is_finite()
                || rotor.speed <= 0.0
                || !rotor.phase.is_finite()
                || !(2..=8).contains(&rotor.blades)
            {
                return Err(format!("{} has invalid rotor dynamics", self.slide));
            }
            if let Some(vibration) = &rotor.vibration {
                validate_channel(&vibration.channel)?;
                validate_range(vibration.range)?;
            }
        }
        for field in &self.bubbles {
            validate_channel(&field.channel)?;
            validate_gate(field.gate.as_deref())?;
            validate_range(field.range)?;
            validate_rect(field.rect, slide, &self.slide)?;
            if field.rect[2] < 2
                || !field.speed.is_finite()
                || field.speed <= 0.0
                || !field.radius.is_finite()
                || field.radius <= 0.0
                || !field.phase.is_finite()
                || !(1..=64).contains(&field.count)
            {
                return Err(format!("{} has invalid bubble dynamics", self.slide));
            }
        }
        Ok(())
    }
}

fn validate_channel(code: &str) -> Result<(), String> {
    if CHANNEL_CODES.contains(&code) {
        Ok(())
    } else {
        Err(format!("unknown animation channel: {code}"))
    }
}

fn validate_discrete(code: &str) -> Result<(), String> {
    if DISCRETE_CODES.contains(&code) {
        Ok(())
    } else {
        Err(format!("animation gate must be discrete: {code}"))
    }
}

fn validate_gate(code: Option<&str>) -> Result<(), String> {
    match code {
        Some(code) => validate_discrete(code),
        None => Ok(()),
    }
}

fn validate_range(range: [f64; 2]) -> Result<(), String> {
    if range[0].is_finite() && range[1].is_finite() && range[0] < range[1] {
        Ok(())
    } else {
        Err(format!("invalid animation range: {range:?}"))
    }
}

fn validate_flow_point(point: [f32; 2], slide: &Slide, name: &str) -> Result<(), String> {
    if !point[0].is_finite()
        || !point[1].is_finite()
        || point[0] < 0.0
        || point[1] < 0.0
        || point[0] > slide.width as f32
        || point[1] > slide.height as f32
    {
        return Err(format!("{name} has an out-of-bounds animation point"));
    }
    Ok(())
}

fn validate_point(point: [i32; 2], slide: &Slide, name: &str) -> Result<(), String> {
    if point[0] < 0 || point[1] < 0 || point[0] > slide.width || point[1] > slide.height {
        return Err(format!("{name} has an out-of-bounds animation point"));
    }
    Ok(())
}

fn validate_rect(rect: [i32; 4], slide: &Slide, name: &str) -> Result<(), String> {
    if rect[0] < 0
        || rect[1] < 0
        || rect[2] <= 0
        || rect[3] <= 0
        || rect[0] + rect[2] > slide.width
        || rect[1] + rect[3] > slide.height
    {
        return Err(format!("{name} has an out-of-bounds animation rect"));
    }
    Ok(())
}

pub fn animation_channel<'a>(
    snapshot: &'a Snapshot,
    code: &str,
) -> Option<&'a crate::ffi::ChannelView> {
    snapshot.channels.iter().find(|channel| {
        channel.code == code && channel.alarms.processing_valid && channel.value.is_finite()
    })
}

pub fn channel_fraction(snapshot: &Snapshot, code: &str, range: [f64; 2]) -> Option<f32> {
    let channel = animation_channel(snapshot, code)?;
    if !range[0].is_finite() || !range[1].is_finite() || range[0] >= range[1] {
        return None;
    }
    Some(((channel.value - range[0]) / (range[1] - range[0])).clamp(0.0, 1.0) as f32)
}

pub fn discrete_on(snapshot: &Snapshot, code: &str) -> Option<bool> {
    let channel = animation_channel(snapshot, code)?;
    channel.discrete.then_some(channel.value > 0.5)
}

pub fn gate_open(snapshot: &Snapshot, gate: Option<&str>) -> bool {
    gate.map(|code| discrete_on(snapshot, code).unwrap_or(false))
        .unwrap_or(true)
}

pub fn motion_allowed(snapshot: &Snapshot) -> bool {
    discrete_on(snapshot, "AL-01") == Some(false)
        && snapshot.channels.iter().all(|channel| {
            channel.alarms.processing_valid
                && channel.raw_value.is_finite()
                && channel.filtered_value.is_finite()
                && channel.value.is_finite()
        })
}

pub fn capsule_cross_section(rect: [i32; 4], y: f32) -> Option<(f32, f32)> {
    let [x, bottom, width, height] = rect;
    if width < height || height <= 0 {
        return None;
    }
    let radius = height as f32 / 2.0;
    let center_y = bottom as f32 + radius;
    let dy = (y - center_y).abs();
    if y < bottom as f32 || y > (bottom + height) as f32 || dy > radius {
        return None;
    }
    let extension = (radius * radius - dy * dy).sqrt();
    let left_center = x as f32 + radius;
    let right_center = (x + width) as f32 - radius;
    Some((left_center - extension, right_center + extension))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::ffi::{AlarmView, ChannelView};
    use crate::slides::{load_slides, slides_dir};
    use std::sync::Arc;

    #[test]
    fn loads_all_canonical_animation_layers() {
        let slides = load_slides(&slides_dir()).expect("canonical slides");
        let animations = load_animations(&slides).expect("canonical animations");
        let expected = [
            (1, 1, 0, 0),
            (1, 1, 0, 0),
            (1, 1, 2, 2),
            (1, 1, 7, 3),
            (1, 1, 3, 2),
        ];
        assert_eq!(animations.len(), expected.len());
        for (layer, expected) in animations.iter().zip(expected) {
            assert_eq!(
                (
                    layer.flows.len(),
                    layer.levels.len(),
                    layer.rotors.len(),
                    layer.bubbles.len()
                ),
                expected
            );
        }
    }

    #[test]
    fn rejects_unknown_channels() {
        let slides = load_slides(&slides_dir()).expect("canonical slides");
        let text = fs::read_to_string(animations_path())
            .expect("animation JSON")
            .replacen("F-101", "UNKNOWN", 1);
        let library: AnimationLibrary = serde_json::from_str(&text).expect("valid JSON");
        assert!(validate_library(&library, &slides).is_err());
    }

    #[test]
    fn interpolates_along_polyline_segments() {
        let flow = FlowPath {
            channel: "F-101".into(),
            gate: None,
            points: vec![[0.0, 0.0], [10.0, 0.0], [10.0, 10.0]],
            speed: 1.0,
            particles: 1,
            phase: 0.0,
            range: [0.0, 160.0],
        };
        assert_eq!(flow.length(), 20.0);
        assert_eq!(flow.point_at_distance(5.0), [5.0, 0.0]);
        assert_eq!(flow.point_at_distance(15.0), [10.0, 5.0]);
    }

    #[test]
    fn capsule_sections_stay_inside_the_vessel() {
        let rect = [73, 59, 75, 30];
        let (left, right) = capsule_cross_section(rect, 74.0).expect("middle section");
        assert!((left - 73.0).abs() < 0.001);
        assert!((right - 148.0).abs() < 0.001);
        let (top_left, top_right) = capsule_cross_section(rect, 89.0).expect("top section");
        assert!(top_left >= 73.0 && top_right <= 148.0 && top_left < top_right);
        assert!(capsule_cross_section(rect, 90.0).is_none());
    }

    fn channel(code: &str, value: f64, discrete: bool) -> ChannelView {
        ChannelView {
            code: code.into(),
            name: code.into(),
            raw_value: value,
            filtered_value: value,
            value,
            low_limit: 0.0,
            high_limit: 160.0,
            has_low_limit: true,
            has_high_limit: true,
            discrete,
            alarm: false,
            alarms: AlarmView {
                processing_valid: true,
                ..AlarmView::default()
            },
        }
    }

    fn snapshot(alarm: bool) -> Snapshot {
        Snapshot {
            channels: vec![
                channel("F-101", 120.0, false),
                channel("M-101", 1.0, true),
                channel("M-102", 0.0, true),
                channel("AL-01", if alarm { 1.0 } else { 0.0 }, true),
            ],
            ..Snapshot::default()
        }
    }

    #[test]
    fn phases_integrate_without_jumps_and_fail_static() {
        let slides = load_slides(&slides_dir()).expect("canonical slides");
        let animations = load_animations(&slides).expect("canonical animations");
        let first = &animations[0];
        let mut motion = SlideMotionState::new(first);
        let normal = Arc::new(snapshot(false));
        motion.advance(first, &normal, 0.5);
        let initial = motion.flow_phases[0];
        assert!(initial > 0.0);
        motion.advance(first, &normal, 0.5);
        assert!(motion.flow_phases[0] >= initial);
        assert!(Arc::ptr_eq(
            motion.render_snapshot.as_ref().expect("cached snapshot"),
            &normal
        ));

        let mut stopped = snapshot(true);
        stopped.channels[0].value = 10.0;
        let stopped = Arc::new(stopped);
        let before_alarm = motion.flow_phases[0];
        let before_clock = motion.render_clock();
        motion.advance(first, &stopped, 0.5);
        assert_eq!(motion.flow_phases[0], before_alarm);
        assert_eq!(motion.render_clock(), before_clock);
        assert_eq!(motion.render_snapshot(&stopped).channels[0].value, 120.0);

        let mut invalid = snapshot(false);
        invalid.channels[0].raw_value = f64::NAN;
        let invalid = Arc::new(invalid);
        motion.advance(first, &invalid, 0.5);
        assert_eq!(motion.flow_phases[0], before_alarm);
        assert_eq!(motion.render_clock(), before_clock);
        assert_eq!(motion.render_snapshot(&invalid).channels[0].value, 120.0);
    }
}
