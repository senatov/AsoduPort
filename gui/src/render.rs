use asodu_gpui::animation::{
    BubbleField, FlowPath, LevelRegion, LevelShape, Rotor, SlideAnimations, SlideMotionState,
    animation_channel, capsule_cross_section, channel_fraction, discrete_on, gate_open,
};
use asodu_gpui::ffi::{ChannelView, IndicatorKind, Mapping, Snapshot};
use asodu_gpui::slides::Slide;
use gpui::{prelude::*, *};
use std::f32::consts::PI;
use std::sync::Arc;

use crate::theme::Theme;

pub struct SlideViewData {
    pub slide: Arc<Slide>,
    pub mapping: Arc<Mapping>,
    pub animations: Arc<SlideAnimations>,
}

fn px_value(value: Pixels) -> f32 {
    value.into()
}

pub fn slide_view(
    data: Arc<SlideViewData>,
    snapshot: Arc<Snapshot>,
    motion: SlideMotionState,
    time: f64,
    panel: bool,
    theme: Theme,
) -> Div {
    div().size_full().child(
        canvas(
            move |_, _, _| {},
            move |bounds, _, window, _| {
                paint_slide(
                    bounds,
                    window,
                    SlideFrame {
                        slide: data.slide.as_ref(),
                        mapping: data.mapping.as_ref(),
                        animations: data.animations.as_ref(),
                        snapshot: snapshot.as_ref(),
                        motion: &motion,
                        time,
                        panel,
                        theme,
                    },
                );
            },
        )
        .size_full(),
    )
}

pub fn trend_view(values: Arc<Vec<f64>>, channel: ChannelView, theme: Theme) -> Div {
    div().size_full().child(
        canvas(
            move |_, _, _| {},
            move |bounds, _, window, _| paint_trend(bounds, window, &values, &channel, theme),
        )
        .size_full(),
    )
}

#[derive(Clone, Copy)]
struct Transform {
    left: f32,
    top: f32,
    scale: f32,
    slide_height: f32,
    area_width: f32,
}

impl Transform {
    fn new(bounds: Bounds<Pixels>, slide: &Slide, panel: bool) -> Self {
        let width = px_value(bounds.size.width).max(1.0);
        let height = px_value(bounds.size.height).max(1.0);
        let area_width = if panel { width * 0.72 } else { width };
        let margin = 12.0_f32.min(width * 0.04).min(height * 0.04);
        let scale = ((area_width - 2.0 * margin).max(1.0) / slide.width as f32)
            .min((height - 2.0 * margin).max(1.0) / slide.height as f32)
            .max(0.0001);
        Self {
            left: px_value(bounds.origin.x) + (area_width - slide.width as f32 * scale) / 2.0,
            top: px_value(bounds.origin.y) + (height - slide.height as f32 * scale) / 2.0,
            scale,
            slide_height: slide.height as f32,
            area_width,
        }
    }

    fn point(&self, x: i32, y: i32) -> Point<Pixels> {
        self.float_point(x as f32, y as f32)
    }

    fn float_point(&self, x: f32, y: f32) -> Point<Pixels> {
        point(
            px(self.left + x * self.scale),
            px(self.top + (self.slide_height - y) * self.scale),
        )
    }

    fn x(&self, x: i32) -> f32 {
        self.left + x as f32 * self.scale
    }

    fn y(&self, y: i32) -> f32 {
        self.top + (self.slide_height - y as f32) * self.scale
    }
}

#[derive(Clone, Copy)]
struct SlideFrame<'a> {
    slide: &'a Slide,
    mapping: &'a Mapping,
    animations: &'a SlideAnimations,
    snapshot: &'a Snapshot,
    motion: &'a SlideMotionState,
    time: f64,
    panel: bool,
    theme: Theme,
}

fn paint_slide(bounds: Bounds<Pixels>, window: &mut Window, frame: SlideFrame<'_>) {
    let SlideFrame {
        slide,
        mapping,
        animations,
        snapshot,
        motion,
        time,
        panel,
        theme,
    } = frame;
    fill_rect(window, bounds, theme.paper);
    let transform = Transform::new(bounds, slide, panel);
    if panel {
        let panel_bounds = Bounds {
            origin: point(
                px(px_value(bounds.origin.x) + transform.area_width),
                bounds.origin.y,
            ),
            size: size(
                px((px_value(bounds.size.width) - transform.area_width).max(0.0)),
                bounds.size.height,
            ),
        };
        fill_rect(window, panel_bounds, theme.paper_panel);
    }

    paint_animation_underlay(window, animations, snapshot, motion, &transform);

    // Batch static geometry by color instead of creating one path per segment.
    for color in 0..16 {
        let mut builder = PathBuilder::stroke(px(if panel { 1.15 } else { 0.65 }));
        let mut any = false;
        for line in slide.lines.iter().filter(|line| line.color == color) {
            builder.move_to(transform.point(line.x0, line.y0));
            builder.line_to(transform.point(line.x1, line.y1));
            any = true;
        }
        if any && let Ok(path) = builder.build() {
            window.paint_path(path, slide_color(color));
        }
    }
    for color in 0..16 {
        let mut fill = PathBuilder::fill();
        let mut stroke = PathBuilder::stroke(px(if panel { 1.0 } else { 0.55 }));
        let mut any = false;
        for polygon in slide
            .polygons
            .iter()
            .filter(|polygon| polygon.color == color)
        {
            if polygon.points.len() < 2 {
                continue;
            }
            let first = polygon.points[0];
            fill.move_to(transform.point(first[0], first[1]));
            stroke.move_to(transform.point(first[0], first[1]));
            for point in polygon.points.iter().skip(1) {
                fill.line_to(transform.point(point[0], point[1]));
                stroke.line_to(transform.point(point[0], point[1]));
            }
            fill.close();
            stroke.close();
            any = true;
        }
        if any && let Ok(path) = fill.build() {
            window.paint_path(path, slide_color(color).alpha(0.20));
        }
        if any && let Ok(path) = stroke.build() {
            window.paint_path(path, slide_color(color));
        }
    }

    paint_animation_overlay(window, animations, snapshot, motion, &transform);

    let phase = (time * 2.0) as i32 & 1;
    for indicator in &mapping.items {
        let Some(channel) = snapshot.channels.get(indicator.channel) else {
            continue;
        };
        match indicator.kind {
            IndicatorKind::Bar => {
                let left = transform.x(indicator.x);
                let right = transform.x(indicator.x + indicator.w);
                let bottom = transform.y(indicator.y);
                let top = transform.y(indicator.y + indicator.h);
                if right <= left || bottom <= top {
                    continue;
                }
                let frame = Bounds {
                    origin: point(px(left), px(top)),
                    size: size(px(right - left), px(bottom - top)),
                };
                fill_rect(window, frame, signal_color(9));
                let range = channel.high_limit - channel.low_limit;
                let fraction = if range > 0.0 {
                    ((channel.value - channel.low_limit) / range).clamp(0.0, 1.0)
                } else {
                    0.0
                };
                let fill_height = (bottom - top) * fraction as f32;
                let fill_bounds = Bounds {
                    origin: point(px(left + 1.0), px(bottom - fill_height)),
                    size: size(px((right - left - 2.0).max(0.0)), px(fill_height)),
                };
                let color = if channel.alarm {
                    if phase != 0 {
                        signal_color(1)
                    } else {
                        signal_color(2)
                    }
                } else {
                    signal_color(4)
                };
                fill_rect(window, fill_bounds, color);
                stroke_rect(window, frame, signal_color(9), 1.0);
            }
            IndicatorKind::Lamp => {
                let center = point(px(transform.x(indicator.x)), px(transform.y(indicator.y)));
                let radius = (indicator.r as f32 * transform.scale).max(2.0);
                let on = if channel.discrete {
                    channel.value > 0.5
                } else {
                    !channel.alarm
                };
                if channel.alarm {
                    paint_circle(
                        window,
                        center,
                        radius,
                        if phase != 0 {
                            signal_color(1)
                        } else {
                            signal_color(2)
                        },
                        true,
                    );
                } else if on {
                    paint_circle(window, center, radius, signal_color(3), true);
                } else {
                    paint_circle(window, center, radius, signal_color(8), false);
                }
            }
        }
    }
    if panel {
        paint_side_panel(bounds, window, snapshot, transform.area_width, phase, theme);
    }
}

#[derive(Clone, Copy)]
struct AnimationContext<'a> {
    snapshot: &'a Snapshot,
    motion: &'a SlideMotionState,
    transform: &'a Transform,
}

fn animation_context<'a>(
    current: &'a Snapshot,
    motion: &'a SlideMotionState,
    transform: &'a Transform,
) -> AnimationContext<'a> {
    AnimationContext {
        snapshot: motion.render_snapshot(current),
        motion,
        transform,
    }
}

fn paint_animation_underlay(
    window: &mut Window,
    animations: &SlideAnimations,
    snapshot: &Snapshot,
    motion: &SlideMotionState,
    transform: &Transform,
) {
    let context = animation_context(snapshot, motion, transform);
    for level in &animations.levels {
        paint_level(window, level, &context);
    }
    for (index, field) in animations.bubbles.iter().enumerate() {
        paint_bubble_field(window, field, index, &context);
    }
    for (index, rotor) in animations.rotors.iter().enumerate() {
        paint_rotor(window, rotor, index, &context);
    }
}

fn paint_animation_overlay(
    window: &mut Window,
    animations: &SlideAnimations,
    snapshot: &Snapshot,
    motion: &SlideMotionState,
    transform: &Transform,
) {
    let context = animation_context(snapshot, motion, transform);
    for (index, flow) in animations.flows.iter().enumerate() {
        paint_flow(window, flow, index, &context);
    }
}

fn animation_rect(rect: [i32; 4], transform: &Transform) -> Bounds<Pixels> {
    let left = transform.x(rect[0]);
    let right = transform.x(rect[0] + rect[2]);
    let bottom = transform.y(rect[1]);
    let top = transform.y(rect[1] + rect[3]);
    Bounds {
        origin: point(px(left), px(top)),
        size: size(px(right - left), px(bottom - top)),
    }
}

fn paint_level(window: &mut Window, level: &LevelRegion, context: &AnimationContext<'_>) {
    let Some(channel) = animation_channel(context.snapshot, &level.channel) else {
        return;
    };
    let Some(fraction) = channel_fraction(context.snapshot, &level.channel, level.range) else {
        return;
    };
    let color = if channel.alarm {
        signal_color(1)
    } else {
        rgb(0x286eaa)
    };
    match level.shape {
        LevelShape::Rectangle => paint_rectangle_level(window, level, fraction, color, context),
        LevelShape::HorizontalCapsule => {
            paint_capsule_level(window, level, fraction, color, context)
        }
    }
}

fn paint_rectangle_level(
    window: &mut Window,
    level: &LevelRegion,
    fraction: f32,
    color: Rgba,
    context: &AnimationContext<'_>,
) {
    let bounds = animation_rect(level.rect, context.transform);
    let width = px_value(bounds.size.width);
    let height = px_value(bounds.size.height);
    let fill_height = height * fraction;
    let surface_y = px_value(bounds.origin.y) + height - fill_height;
    fill_rect(
        window,
        Bounds {
            origin: point(px(px_value(bounds.origin.x)), px(surface_y)),
            size: size(px(width), px(fill_height)),
        },
        color.alpha(0.18),
    );
    let mut surface = PathBuilder::stroke(px(1.2));
    surface.move_to(point(px(px_value(bounds.origin.x)), px(surface_y)));
    surface.line_to(point(px(px_value(bounds.origin.x) + width), px(surface_y)));
    if let Ok(path) = surface.build() {
        window.paint_path(path, color.alpha(0.72));
    }
}

fn paint_capsule_level(
    window: &mut Window,
    level: &LevelRegion,
    fraction: f32,
    color: Rgba,
    context: &AnimationContext<'_>,
) {
    if fraction <= 0.0 {
        return;
    }
    let bottom = level.rect[1] as f32;
    let surface_y = bottom + level.rect[3] as f32 * fraction;
    let mut left_points = Vec::with_capacity(33);
    let mut right_points = Vec::with_capacity(33);
    for step in 0..=32 {
        let y = bottom + (surface_y - bottom) * step as f32 / 32.0;
        if let Some((left, right)) = capsule_cross_section(level.rect, y) {
            left_points.push((left, y));
            right_points.push((right, y));
        }
    }
    if left_points.len() < 2 {
        return;
    }
    let mut fill = PathBuilder::fill();
    fill.move_to(
        context
            .transform
            .float_point(left_points[0].0, left_points[0].1),
    );
    for (x, y) in left_points.iter().skip(1) {
        fill.line_to(context.transform.float_point(*x, *y));
    }
    for (x, y) in right_points.iter().rev() {
        fill.line_to(context.transform.float_point(*x, *y));
    }
    fill.close();
    if let Ok(path) = fill.build() {
        window.paint_path(path, color.alpha(0.20));
    }
    if let Some((left, right)) = capsule_cross_section(level.rect, surface_y) {
        let mut surface = PathBuilder::stroke(px(1.2));
        surface.move_to(context.transform.float_point(left, surface_y));
        surface.line_to(context.transform.float_point(right, surface_y));
        if let Ok(path) = surface.build() {
            window.paint_path(path, color.alpha(0.72));
        }
    }
}

fn hash01(index: usize, phase: f32) -> f32 {
    let value = (index + 1) as f32 * 0.618_034 + phase * 17.0;
    value - value.floor()
}

fn paint_bubble_field(
    window: &mut Window,
    field: &BubbleField,
    field_index: usize,
    context: &AnimationContext<'_>,
) {
    if !gate_open(context.snapshot, field.gate.as_deref()) {
        return;
    }
    let Some(channel) = animation_channel(context.snapshot, &field.channel) else {
        return;
    };
    let Some(activity) = channel_fraction(context.snapshot, &field.channel, field.range) else {
        return;
    };
    if activity <= 0.0 {
        return;
    }
    let phase = context
        .motion
        .bubble_phases
        .get(field_index)
        .copied()
        .unwrap_or(0.0) as f32;
    let [x, y, width, height] = field.rect;
    let color = if channel.alarm {
        signal_color(1)
    } else {
        rgb(0x007c91)
    };
    let time = context.motion.render_clock() as f32;
    for index in 0..field.count {
        let horizontal = hash01(index * 3, field.phase);
        let vertical = hash01(index * 3 + 1, field.phase);
        let variation = 0.75 + 0.5 * hash01(index * 3 + 2, field.phase);
        let travel = (phase * variation + vertical * height as f32) % height as f32;
        let drift = (time * 0.8 + index as f32).sin() * 1.2;
        let bubble_x = (x as f32 + horizontal * width as f32 + drift)
            .clamp(x as f32 + 1.0, (x + width - 1) as f32);
        let bubble_y = y as f32 + travel;
        let center = context.transform.float_point(bubble_x, bubble_y);
        let radius = (field.radius * variation * context.transform.scale).max(0.65);
        paint_circle(window, center, radius, color.alpha(0.42), true);
    }
}

fn paint_flow(
    window: &mut Window,
    flow: &FlowPath,
    flow_index: usize,
    context: &AnimationContext<'_>,
) {
    if !gate_open(context.snapshot, flow.gate.as_deref()) {
        return;
    }
    let Some(channel) = animation_channel(context.snapshot, &flow.channel) else {
        return;
    };
    let Some(activity) = channel_fraction(context.snapshot, &flow.channel, flow.range) else {
        return;
    };
    let length = flow.length();
    if length <= 0.0 || activity <= 0.0 {
        return;
    }
    let phase = context
        .motion
        .flow_phases
        .get(flow_index)
        .copied()
        .unwrap_or(0.0) as f32;
    let color = if channel.alarm {
        signal_color(1)
    } else {
        rgb(0x005f73)
    };
    let spacing = length / flow.particles as f32;
    for index in 0..flow.particles {
        let distance = (phase + index as f32 * spacing + flow.phase * length) % length;
        let position = flow.point_at_distance(distance);
        let center = context.transform.float_point(position[0], position[1]);
        if distance > 5.0 {
            let tail = flow.point_at_distance(distance - 5.0);
            let mut builder =
                PathBuilder::stroke(px((context.transform.scale * 1.4).clamp(0.6, 2.2)));
            builder.move_to(context.transform.float_point(tail[0], tail[1]));
            builder.line_to(center);
            if let Ok(path) = builder.build() {
                window.paint_path(path, color.alpha(0.38));
            }
        }
        let radius = (context.transform.scale * 1.8).clamp(0.75, 2.8);
        paint_circle(window, center, radius, color.alpha(0.82), true);
    }
}

fn paint_rotor(
    window: &mut Window,
    rotor: &Rotor,
    rotor_index: usize,
    context: &AnimationContext<'_>,
) {
    if !gate_open(context.snapshot, rotor.gate.as_deref())
        || discrete_on(context.snapshot, &rotor.channel) != Some(true)
    {
        return;
    }
    let Some(channel) = animation_channel(context.snapshot, &rotor.channel) else {
        return;
    };
    let vibration = rotor
        .vibration
        .as_ref()
        .map(|vibration| {
            channel_fraction(context.snapshot, &vibration.channel, vibration.range).unwrap_or(0.0)
        })
        .unwrap_or(0.0);
    let time = context.motion.render_clock() as f32;
    let center_x = rotor.center[0] as f32 + (time * 31.0 + rotor.phase).sin() * 0.55 * vibration;
    let center_y =
        rotor.center[1] as f32 + (time * 27.0 + rotor.phase * 1.3).cos() * 0.35 * vibration;
    let center = context.transform.float_point(center_x, center_y);
    let color = if channel.alarm {
        signal_color(1)
    } else {
        rgb(0x005f73)
    };
    let angle = context
        .motion
        .rotor_phases
        .get(rotor_index)
        .copied()
        .unwrap_or(0.0) as f32
        + rotor.phase;
    let mut blades = PathBuilder::stroke(px((context.transform.scale * 1.5).clamp(0.8, 2.4)));
    for blade in 0..rotor.blades {
        let blade_angle = angle + 2.0 * PI * blade as f32 / rotor.blades as f32;
        let (sin, cos) = blade_angle.sin_cos();
        let start = context.transform.float_point(
            center_x + cos * rotor.radius * 0.12,
            center_y + sin * rotor.radius * 0.12,
        );
        let end = context.transform.float_point(
            center_x + cos * rotor.radius * 0.68,
            center_y + sin * rotor.radius * 0.68,
        );
        blades.move_to(start);
        blades.line_to(end);
    }
    if let Ok(path) = blades.build() {
        window.paint_path(path, color.alpha(0.78));
    }
    paint_circle(
        window,
        center,
        1.4_f32.max(context.transform.scale),
        color,
        true,
    );
}

fn paint_side_panel(
    bounds: Bounds<Pixels>,
    window: &mut Window,
    snapshot: &Snapshot,
    slide_width: f32,
    phase: i32,
    theme: Theme,
) {
    let panel_x = px_value(bounds.origin.x) + slide_width + 18.0;
    let panel_w = (px_value(bounds.size.width) - slide_width - 36.0).max(1.0);
    let top = px_value(bounds.origin.y) + 24.0;
    let lamp_spacing = (panel_w / 3.0).max(1.0);
    for (index, channel_index) in [6_usize, 7, 8].into_iter().enumerate() {
        let Some(channel) = snapshot.channels.get(channel_index) else {
            continue;
        };
        let center = point(
            px(panel_x + lamp_spacing * (index as f32 + 0.5)),
            px(top + 18.0),
        );
        let on = channel.value > 0.5;
        if channel.alarm {
            paint_circle(
                window,
                center,
                12.0,
                if phase != 0 {
                    signal_color(1)
                } else {
                    signal_color(2)
                },
                true,
            );
        } else if on {
            paint_circle(window, center, 12.0, signal_color(3), true);
        } else {
            paint_circle(window, center, 12.0, signal_color(8), false);
        }
    }

    let base_y = px_value(bounds.origin.y) + px_value(bounds.size.height) - 42.0;
    let max_height = (px_value(bounds.size.height) * 0.62).max(1.0);
    let bar_width = (panel_w / 6.0 - 12.0).max(3.0);
    for (index, channel) in snapshot.channels.iter().take(6).enumerate() {
        let x = panel_x + index as f32 * (panel_w / 6.0) + 6.0;
        let frame = Bounds {
            origin: point(px(x), px(base_y - max_height)),
            size: size(px(bar_width), px(max_height)),
        };
        stroke_rect(window, frame, signal_color(9), 1.0);
        let range = channel.high_limit - channel.low_limit;
        let fraction = if range > 0.0 {
            ((channel.value - channel.low_limit) / range).clamp(0.0, 1.0)
        } else {
            0.0
        };
        let height = max_height * fraction as f32;
        let fill = Bounds {
            origin: point(px(x + 1.0), px(base_y - height)),
            size: size(px((bar_width - 2.0).max(0.0)), px(height)),
        };
        fill_rect(
            window,
            fill,
            if channel.alarm {
                if phase != 0 {
                    signal_color(1)
                } else {
                    signal_color(2)
                }
            } else {
                signal_color(4)
            },
        );
    }
    let _ = theme;
}

fn paint_trend(
    bounds: Bounds<Pixels>,
    window: &mut Window,
    values: &[f64],
    channel: &ChannelView,
    theme: Theme,
) {
    fill_rect(window, bounds, theme.paper);
    let left = px_value(bounds.origin.x) + 12.0;
    let top = px_value(bounds.origin.y) + 12.0;
    let width = (px_value(bounds.size.width) - 24.0).max(1.0);
    let height = (px_value(bounds.size.height) - 24.0).max(1.0);
    let mut grid = PathBuilder::stroke(px(0.5));
    for index in 0..=4 {
        let y = top + height * index as f32 / 4.0;
        grid.move_to(point(px(left), px(y)));
        grid.line_to(point(px(left + width), px(y)));
    }
    if let Ok(path) = grid.build() {
        window.paint_path(path, theme.line);
    }
    if values.len() < 2 {
        return;
    }
    let data_min = values.iter().copied().fold(f64::INFINITY, f64::min);
    let data_max = values.iter().copied().fold(f64::NEG_INFINITY, f64::max);
    let mut minimum = if channel.has_low_limit {
        channel.low_limit.min(data_min)
    } else {
        data_min
    };
    let mut maximum = if channel.has_high_limit {
        channel.high_limit.max(data_max)
    } else {
        data_max
    };
    if !minimum.is_finite() || !maximum.is_finite() || minimum >= maximum {
        minimum = data_min;
        maximum = data_max;
    }
    if minimum >= maximum {
        minimum -= 0.5;
        maximum += 0.5;
    }
    let padding = (maximum - minimum) * 0.08;
    minimum -= padding;
    maximum += padding;
    let mut builder = PathBuilder::stroke(px(2.0));
    for (index, value) in values.iter().enumerate() {
        let x = left + width * index as f32 / (values.len() - 1) as f32;
        let y = top + height * (maximum - *value) as f32 / (maximum - minimum) as f32;
        let point = point(px(x), px(y));
        if index == 0 {
            builder.move_to(point);
        } else {
            builder.line_to(point);
        }
    }
    if let Ok(path) = builder.build() {
        window.paint_path(
            path,
            if channel.alarm {
                signal_color(1)
            } else {
                signal_color(4)
            },
        );
    }
}

fn fill_rect(window: &mut Window, bounds: Bounds<Pixels>, color: Rgba) {
    if px_value(bounds.size.width) <= 0.0 || px_value(bounds.size.height) <= 0.0 {
        return;
    }
    window.paint_quad(quad(
        bounds,
        px(0.0),
        color,
        px(0.0),
        transparent_black(),
        Default::default(),
    ));
}

fn stroke_rect(window: &mut Window, bounds: Bounds<Pixels>, color: Rgba, width: f32) {
    let mut builder = PathBuilder::stroke(px(width));
    let origin = bounds.origin;
    let end = point(
        px(px_value(bounds.origin.x) + px_value(bounds.size.width)),
        px(px_value(bounds.origin.y) + px_value(bounds.size.height)),
    );
    builder.move_to(origin);
    builder.line_to(point(px(px_value(end.x)), px(px_value(origin.y))));
    builder.line_to(end);
    builder.line_to(point(px(px_value(origin.x)), px(px_value(end.y))));
    builder.close();
    if let Ok(path) = builder.build() {
        window.paint_path(path, color);
    }
}

fn paint_circle(
    window: &mut Window,
    center: Point<Pixels>,
    radius: f32,
    color: Rgba,
    filled: bool,
) {
    let mut builder = if filled {
        PathBuilder::fill()
    } else {
        PathBuilder::stroke(px(1.5))
    };
    for index in 0..=32 {
        let angle = 2.0 * PI * index as f32 / 32.0;
        let point = point(
            px(px_value(center.x) + radius * angle.cos()),
            px(px_value(center.y) + radius * angle.sin()),
        );
        if index == 0 {
            builder.move_to(point);
        } else {
            builder.line_to(point);
        }
    }
    builder.close();
    if let Ok(path) = builder.build() {
        window.paint_path(path, color);
    }
}

fn slide_color(index: i32) -> Rgba {
    match index {
        0 => rgb(0x000000),
        1 | 10 => rgb(0x23914b),
        2 => rgb(0x00aa00),
        3 => rgb(0x00aaaa),
        4 => rgb(0xaa0000),
        5 => rgb(0xaa00aa),
        6 => rgb(0xaa5500),
        7 | 15 => rgb(0x463728),
        8 => rgb(0x7d7364),
        9 => rgb(0x5555ff),
        11 => rgb(0x55ffff),
        12 => rgb(0xff5555),
        13 => rgb(0xff55ff),
        14 => rgb(0xffff55),
        _ => rgb(0x463728),
    }
}

fn signal_color(index: i32) -> Rgba {
    match index {
        1 => rgb(0xd22d28),
        2 => rgb(0xe6aa1e),
        3 => rgb(0x23914b),
        4 => rgb(0x286eaa),
        8 => rgb(0x7d7364),
        9 => rgb(0xa09178),
        _ => rgb(0x463728),
    }
}
