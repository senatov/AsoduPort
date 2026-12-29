use crate::ffi::ChannelView;

pub fn active_limits_text(channel: &ChannelView, precision: usize) -> String {
    let value = |raw: f64, present: bool| {
        if present {
            format!("{raw:.precision$}")
        } else {
            "unset".to_string()
        }
    };
    format!(
        "{} .. {}",
        value(channel.low_limit, channel.has_low_limit),
        value(channel.high_limit, channel.has_high_limit)
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    fn channel() -> ChannelView {
        ChannelView {
            code: "T-101".into(),
            name: "Temperature".into(),
            raw_value: 0.0,
            filtered_value: 0.0,
            value: 0.0,
            low_limit: 60.0,
            high_limit: 85.0,
            has_low_limit: true,
            has_high_limit: false,
            discrete: false,
            alarm: false,
            alarms: Default::default(),
        }
    }

    #[test]
    fn nullable_limits_are_rendered_independently() {
        assert_eq!(active_limits_text(&channel(), 1), "60.0 .. unset");
        let mut both = channel();
        both.has_high_limit = true;
        assert_eq!(active_limits_text(&both, 2), "60.00 .. 85.00");
    }
}
