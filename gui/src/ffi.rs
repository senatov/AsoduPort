use std::ffi::CString;
use std::os::raw::{c_char, c_int};
use std::path::Path;
use std::ptr::NonNull;

const MAX_CHANNELS: usize = 16;
const MAX_COMPUTED: usize = 8;
const MAX_REPORTS: usize = 200;
const MAX_INDICATORS: usize = 64;
const ERROR_CAPACITY: usize = 512;

#[repr(C)]
pub struct AsoduDemo {
    _private: [u8; 0],
}

#[repr(C)]
pub struct AsoduFfiChannel {
    pub code: [c_char; 16],
    pub name: [c_char; 64],
    pub raw_value: f64,
    pub filtered_value: f64,
    pub value: f64,
    pub low_limit: f64,
    pub high_limit: f64,
    pub low_limit_set: c_int,
    pub high_limit_set: c_int,
    pub discrete: c_int,
    pub alarm: c_int,
    pub processing_valid: c_int,
    pub validity_alarm: c_int,
    pub regulation_alarm: c_int,
    pub rate_alarm: c_int,
    pub error: [c_char; 128],
}

#[repr(C)]
pub struct AsoduFfiComputed {
    pub report_code: [c_char; 16],
    pub base_tag_code: [c_char; 16],
    pub mode: c_int,
    pub value: f64,
    pub sample_count: u64,
    pub valid: c_int,
    pub archive_enabled: c_int,
    pub error: [c_char; 128],
}

#[repr(C)]
pub struct AsoduFfiReport {
    pub report_code: [c_char; 16],
    pub year: c_int,
    pub month: c_int,
    pub day: c_int,
    pub shift: c_int,
    pub value: f64,
    pub sample_count: u64,
    pub period_start: i64,
    pub period_end: i64,
}

#[repr(C)]
pub struct AsoduFfiSnapshot {
    pub channel_count: usize,
    pub channels: [AsoduFfiChannel; MAX_CHANNELS],
    pub computed_count: usize,
    pub computed: [AsoduFfiComputed; MAX_COMPUTED],
    pub report_count: usize,
    pub reports: [AsoduFfiReport; MAX_REPORTS],
    pub shift_label: [c_char; 128],
}

#[repr(C)]
pub struct AsoduFfiIndicator {
    pub channel: c_int,
    pub kind: c_int,
    pub x: c_int,
    pub y: c_int,
    pub w: c_int,
    pub h: c_int,
    pub r: c_int,
}

#[repr(C)]
pub struct AsoduFfiMapping {
    pub count: usize,
    pub mapped_count: usize,
    pub unmapped_count: usize,
    pub invalid_count: usize,
    pub items: [AsoduFfiIndicator; MAX_INDICATORS],
}

unsafe extern "C" {
    fn asodu_demo_create(
        database_path: *const c_char,
        error: *mut c_char,
        error_capacity: usize,
    ) -> *mut AsoduDemo;
    fn asodu_demo_destroy(demo: *mut AsoduDemo);
    fn asodu_demo_advance(
        demo: *mut AsoduDemo,
        simulation_time: f64,
        error: *mut c_char,
        error_capacity: usize,
    ) -> c_int;
    fn asodu_demo_persist(
        demo: *mut AsoduDemo,
        simulation_time: f64,
        error: *mut c_char,
        error_capacity: usize,
    ) -> c_int;
    fn asodu_demo_snapshot(demo: *mut AsoduDemo, output: *mut AsoduFfiSnapshot) -> c_int;
    fn asodu_demo_load_indicators(
        demo: *mut AsoduDemo,
        slide_index: c_int,
        file: *const c_char,
        slide_width: c_int,
        slide_height: c_int,
        output: *mut AsoduFfiMapping,
        error: *mut c_char,
        error_capacity: usize,
    ) -> c_int;
}

#[derive(Clone, Debug, Default)]
pub struct AlarmView {
    pub processing_valid: bool,
    pub validity: bool,
    pub regulation: bool,
    pub rate: bool,
    pub error: String,
}

#[derive(Clone, Debug)]
pub struct ChannelView {
    pub code: String,
    pub name: String,
    pub raw_value: f64,
    pub filtered_value: f64,
    pub value: f64,
    pub low_limit: f64,
    pub high_limit: f64,
    pub has_low_limit: bool,
    pub has_high_limit: bool,
    pub discrete: bool,
    pub alarm: bool,
    pub alarms: AlarmView,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ComputedMode {
    Average,
    Integral,
}

#[derive(Clone, Debug)]
pub struct ComputedView {
    pub report_code: String,
    pub base_tag_code: String,
    pub mode: ComputedMode,
    pub value: f64,
    pub sample_count: u64,
    pub valid: bool,
    pub archive_enabled: bool,
    pub error: String,
}

#[derive(Clone, Debug)]
pub struct ReportView {
    pub report_code: String,
    pub year: i32,
    pub month: i32,
    pub day: i32,
    pub shift: i32,
    pub value: f64,
    pub sample_count: u64,
    pub period_start: i64,
    pub period_end: i64,
}

#[derive(Clone, Debug, Default)]
pub struct Snapshot {
    pub channels: Vec<ChannelView>,
    pub computed: Vec<ComputedView>,
    pub reports: Vec<ReportView>,
    pub shift_label: String,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum IndicatorKind {
    Bar,
    Lamp,
}

#[derive(Clone, Copy, Debug)]
pub struct Indicator {
    pub channel: usize,
    pub kind: IndicatorKind,
    pub x: i32,
    pub y: i32,
    pub w: i32,
    pub h: i32,
    pub r: i32,
}

#[derive(Clone, Debug, Default)]
pub struct Mapping {
    pub mapped: usize,
    pub unmapped: usize,
    pub invalid: usize,
    pub items: Vec<Indicator>,
}

pub struct Backend {
    handle: NonNull<AsoduDemo>,
}

// Safety: the owner serializes every call with a Mutex. SQLite is opened with
// SQLITE_OPEN_FULLMUTEX as a second line of defense; no call runs concurrently.
unsafe impl Send for Backend {}

impl Backend {
    pub fn new(database: &Path) -> Result<Self, String> {
        let path = database
            .to_str()
            .ok_or_else(|| "database path is not UTF-8".to_string())?;
        let path = CString::new(path).map_err(|_| "database path contains NUL".to_string())?;
        let mut error = [0 as c_char; ERROR_CAPACITY];
        // Safety: path and error are valid for the call; the returned handle is
        // owned by Backend and destroyed exactly once in Drop.
        let handle = unsafe { asodu_demo_create(path.as_ptr(), error.as_mut_ptr(), error.len()) };
        let handle = NonNull::new(handle).ok_or_else(|| fixed_text(&error))?;
        Ok(Self { handle })
    }

    pub fn advance(&mut self, simulation_time: f64) -> Result<(), String> {
        let mut error = [0 as c_char; ERROR_CAPACITY];
        // Safety: self owns a live handle and error points to writable storage.
        let status = unsafe {
            asodu_demo_advance(
                self.handle.as_ptr(),
                simulation_time,
                error.as_mut_ptr(),
                error.len(),
            )
        };
        status_result(status, &error)
    }

    pub fn persist(&mut self, simulation_time: f64) -> Result<(), String> {
        let mut error = [0 as c_char; ERROR_CAPACITY];
        // Safety: self owns a live handle and error points to writable storage.
        let status = unsafe {
            asodu_demo_persist(
                self.handle.as_ptr(),
                simulation_time,
                error.as_mut_ptr(),
                error.len(),
            )
        };
        status_result(status, &error)
    }

    pub fn snapshot(&self) -> Result<Snapshot, String> {
        // Safety: all C structs are plain old data and zero is a valid empty
        // representation. C++ caps every count to its declared array size.
        let mut raw: AsoduFfiSnapshot = unsafe { std::mem::zeroed() };
        // Safety: self owns a live handle and raw is writable and properly aligned.
        if unsafe { asodu_demo_snapshot(self.handle.as_ptr(), &mut raw) } == 0 {
            return Err("native snapshot failed".into());
        }
        let channels = raw
            .channels
            .iter()
            .take(raw.channel_count.min(MAX_CHANNELS))
            .map(channel_from_ffi)
            .collect();
        let computed = raw
            .computed
            .iter()
            .take(raw.computed_count.min(MAX_COMPUTED))
            .map(computed_from_ffi)
            .collect();
        let reports = raw
            .reports
            .iter()
            .take(raw.report_count.min(MAX_REPORTS))
            .map(report_from_ffi)
            .collect();
        Ok(Snapshot {
            channels,
            computed,
            reports,
            shift_label: fixed_text(&raw.shift_label),
        })
    }

    pub fn load_indicators(
        &mut self,
        slide_index: usize,
        file: &str,
        slide_width: i32,
        slide_height: i32,
    ) -> Result<Mapping, String> {
        let slide_index = c_int::try_from(slide_index)
            .map_err(|_| "slide index exceeds the native FFI range".to_string())?;
        let file = CString::new(file).map_err(|_| "slide file contains NUL".to_string())?;
        // Safety: the mapping is plain old data and zero is a valid empty value.
        let mut raw: AsoduFfiMapping = unsafe { std::mem::zeroed() };
        let mut error = [0 as c_char; ERROR_CAPACITY];
        // Safety: all pointers are valid for this call and self owns the handle.
        let status = unsafe {
            asodu_demo_load_indicators(
                self.handle.as_ptr(),
                slide_index,
                file.as_ptr(),
                slide_width,
                slide_height,
                &mut raw,
                error.as_mut_ptr(),
                error.len(),
            )
        };
        if status == 0 {
            return Err(fixed_text(&error));
        }
        let items = raw
            .items
            .iter()
            .take(raw.count.min(MAX_INDICATORS))
            .map(|item| Indicator {
                channel: item.channel.max(0) as usize,
                kind: if item.kind == 0 {
                    IndicatorKind::Bar
                } else {
                    IndicatorKind::Lamp
                },
                x: item.x,
                y: item.y,
                w: item.w,
                h: item.h,
                r: item.r,
            })
            .collect();
        Ok(Mapping {
            mapped: raw.mapped_count,
            unmapped: raw.unmapped_count,
            invalid: raw.invalid_count,
            items,
        })
    }
}

impl Drop for Backend {
    fn drop(&mut self) {
        // Safety: handle was returned by asodu_demo_create and is destroyed once.
        unsafe { asodu_demo_destroy(self.handle.as_ptr()) };
    }
}

fn status_result(status: c_int, error: &[c_char; ERROR_CAPACITY]) -> Result<(), String> {
    if status == 0 {
        Err(fixed_text(error))
    } else {
        Ok(())
    }
}

fn fixed_text(chars: &[c_char]) -> String {
    let length = chars
        .iter()
        .position(|character| *character == 0)
        .unwrap_or(chars.len());
    // Safety: chars is a live slice and length is bounded by that slice.
    let bytes = unsafe { std::slice::from_raw_parts(chars.as_ptr().cast::<u8>(), length) };
    String::from_utf8_lossy(bytes).into_owned()
}

fn channel_from_ffi(raw: &AsoduFfiChannel) -> ChannelView {
    ChannelView {
        code: fixed_text(&raw.code),
        name: fixed_text(&raw.name),
        raw_value: raw.raw_value,
        filtered_value: raw.filtered_value,
        value: raw.value,
        low_limit: raw.low_limit,
        high_limit: raw.high_limit,
        has_low_limit: raw.low_limit_set != 0,
        has_high_limit: raw.high_limit_set != 0,
        discrete: raw.discrete != 0,
        alarm: raw.alarm != 0,
        alarms: AlarmView {
            processing_valid: raw.processing_valid != 0,
            validity: raw.validity_alarm != 0,
            regulation: raw.regulation_alarm != 0,
            rate: raw.rate_alarm != 0,
            error: fixed_text(&raw.error),
        },
    }
}

fn computed_from_ffi(raw: &AsoduFfiComputed) -> ComputedView {
    ComputedView {
        report_code: fixed_text(&raw.report_code),
        base_tag_code: fixed_text(&raw.base_tag_code),
        mode: if raw.mode == 0 {
            ComputedMode::Average
        } else {
            ComputedMode::Integral
        },
        value: raw.value,
        sample_count: raw.sample_count,
        valid: raw.valid != 0,
        archive_enabled: raw.archive_enabled != 0,
        error: fixed_text(&raw.error),
    }
}

fn report_from_ffi(raw: &AsoduFfiReport) -> ReportView {
    ReportView {
        report_code: fixed_text(&raw.report_code),
        year: raw.year,
        month: raw.month,
        day: raw.day,
        shift: raw.shift,
        value: raw.value,
        sample_count: raw.sample_count,
        period_start: raw.period_start,
        period_end: raw.period_end,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn database_copy() -> std::path::PathBuf {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("clock")
            .as_nanos();
        let path =
            std::env::temp_dir().join(format!("asodu-gpui-ffi-{}-{unique}.db", std::process::id()));
        let canonical = Path::new(env!("CARGO_MANIFEST_DIR")).join("../data/asodu.db");
        fs::copy(canonical, &path).expect("copy canonical database");
        path
    }

    #[test]
    fn runtime_snapshot_and_indicators_cross_the_ffi_boundary() {
        let path = database_copy();
        let mut backend = Backend::new(&path).expect("create backend");
        let initial = backend.snapshot().expect("initial snapshot");
        assert_eq!(initial.channels.len(), 9);
        assert_eq!(initial.computed.len(), 5);
        assert_eq!(initial.reports.len(), 52);
        assert!(initial.channels[0].has_low_limit);
        assert!(initial.channels[0].has_high_limit);
        backend.advance(0.0).expect("advance");
        let snapshot = backend.snapshot().expect("advanced snapshot");
        let temperature = &snapshot.channels[0];
        assert!((temperature.value - 100.0 * temperature.raw_value.sqrt()).abs() < 1e-9);
        backend.persist(0.0).expect("persist");
        for time in [2.0, 3.0, 7.0] {
            backend.advance(time).expect("advance shift clock");
        }
        backend.persist(7.0).expect("persist reports");
        let snapshot = backend.snapshot().expect("report snapshot");
        assert!(
            snapshot
                .reports
                .iter()
                .any(|report| report.sample_count > 0 && report.shift == 1)
        );
        let mapping = backend
            .load_indicators(0, "mel_01.json", 572, 414)
            .expect("MEL_01 mapping");
        assert_eq!(
            (mapping.mapped, mapping.unmapped, mapping.items.len()),
            (8, 0, 8)
        );
        let first = mapping.items[0];
        assert_eq!((first.x, first.y, first.w, first.h), (68, 233, 8, 95));
        assert!(
            backend
                .load_indicators(usize::MAX, "mel_01.json", 572, 414)
                .is_err()
        );
        drop(backend);
        fs::remove_file(path).expect("remove temporary database");
    }
}
