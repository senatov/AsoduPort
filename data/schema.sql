PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS app_meta (
    key TEXT PRIMARY KEY,
    value TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS migration_tables (
    table_name TEXT PRIMARY KEY,
    source_file TEXT NOT NULL,
    record_length INTEGER NOT NULL,
    declared_records INTEGER,
    migrated_records INTEGER NOT NULL,
    source_sha256 TEXT NOT NULL,
    count_matches INTEGER
);

CREATE TABLE IF NOT EXISTS legacy_records (
    record_id INTEGER PRIMARY KEY,
    source_file TEXT NOT NULL,
    record_index INTEGER NOT NULL,
    record_length INTEGER NOT NULL,
    raw BLOB NOT NULL,
    sha256 TEXT NOT NULL,
    UNIQUE (source_file, record_index)
);

CREATE TABLE IF NOT EXISTS dictionary_shops (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    code INTEGER NOT NULL,
    name TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS dictionary_units (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    shop_code INTEGER NOT NULL,
    unit_code INTEGER NOT NULL,
    name TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS dictionary_variables (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    line_code INTEGER NOT NULL,
    variable_code INTEGER NOT NULL,
    key_hex TEXT NOT NULL,
    name TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS dictionary_discrete_variables (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    line_code INTEGER NOT NULL,
    variable_code INTEGER NOT NULL,
    key_hex TEXT NOT NULL,
    name TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS dictionary_panels (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    panel_key TEXT NOT NULL,
    name TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS dictionary_devices (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    device_code INTEGER NOT NULL,
    name TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS config_timing (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    days INTEGER NOT NULL,
    shifts INTEGER NOT NULL,
    s_b_m_json TEXT NOT NULL,
    s_t_m_json TEXT NOT NULL,
    h_b_json TEXT NOT NULL,
    m_b_json TEXT NOT NULL,
    h_t_json TEXT NOT NULL,
    m_t_json TEXT NOT NULL,
    integr INTEGER NOT NULL,
    arch INTEGER NOT NULL,
    curr INTEGER NOT NULL,
    mnemo INTEGER NOT NULL,
    graf INTEGER NOT NULL,
    a_r_copy INTEGER NOT NULL,
    navigate INTEGER NOT NULL,
    report_drive_n INTEGER NOT NULL,
    fl_save BLOB NOT NULL,
    reserved BLOB NOT NULL
);

CREATE TABLE IF NOT EXISTS config_monitoring (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    subroutine_code TEXT NOT NULL,
    frequency INTEGER NOT NULL,
    first_flag TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS config_windows (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    window_code TEXT NOT NULL,
    device_code TEXT NOT NULL,
    top_bound INTEGER NOT NULL,
    bottom_bound INTEGER NOT NULL,
    left_bound INTEGER NOT NULL,
    right_bound INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS config_panel_items (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    panel_key TEXT NOT NULL,
    shop_code INTEGER NOT NULL,
    unit_code INTEGER NOT NULL,
    variable_key TEXT NOT NULL,
    all_nums INTEGER NOT NULL,
    dec_nums INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS config_multiplexers (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    port INTEGER NOT NULL,
    comm INTEGER NOT NULL,
    on_off INTEGER NOT NULL,
    tries INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS config_analog_passports (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    tag_key TEXT NOT NULL,
    shop_code INTEGER NOT NULL,
    unit_code INTEGER NOT NULL,
    -- Bytes 2..3 are KA. The acquisition Pass structure starts at byte 4;
    -- stale on_off/tries names in the old C++ header are intentionally absent.
    variable_key TEXT NOT NULL,
    port INTEGER NOT NULL,
    comm INTEGER NOT NULL,
    chan INTEGER NOT NULL,
    sign INTEGER NOT NULL,
    lbc REAL, hbc REAL, lrb REAL, hrb REAL, lsb REAL, hsb REAL,
    lbk REAL, hbk REAL, hbe REAL, lbe REAL,
    bkb REAL, bkc REAL, bkd REAL, bke REAL,
    cr_t REAL, cr_p REAL, acor REAL, bcor REAL, ccor REAL, dcor REAL,
    k_ftr REAL,
    count_max INTEGER NOT NULL,
    archive_max INTEGER NOT NULL,
    archive_depth INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS config_computed_passports (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    tag_key TEXT NOT NULL,
    shop_code INTEGER NOT NULL,
    unit_code INTEGER NOT NULL,
    variable_key TEXT NOT NULL,
    base_shop_code INTEGER NOT NULL,
    base_unit_code INTEGER NOT NULL,
    analog_key TEXT NOT NULL,
    count_obr INTEGER NOT NULL,
    flags INTEGER NOT NULL,
    lrb REAL,
    hrb REAL,
    count_arc INTEGER NOT NULL,
    depth_arc INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS config_slide_catalog (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    slide_name TEXT NOT NULL,
    file_name TEXT NOT NULL,
    slide_code INTEGER NOT NULL,
    background_code INTEGER NOT NULL,
    color_raw BLOB NOT NULL
);

CREATE TABLE IF NOT EXISTS config_mimic_elements (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    slide_code INTEGER NOT NULL,
    -- G11 bytes 2..5 are one four-byte C2 key (Kod), not four I/O fields.
    tag_key TEXT NOT NULL,
    element_type TEXT NOT NULL,
    x0 INTEGER NOT NULL,
    y0 INTEGER NOT NULL,
    x2 INTEGER NOT NULL,
    y2 INTEGER NOT NULL,
    color INTEGER NOT NULL,
    r_meaning INTEGER NOT NULL,
    reserved BLOB NOT NULL
);

CREATE TABLE IF NOT EXISTS runtime_analog_current (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    tag_key TEXT NOT NULL,
    shop_code INTEGER NOT NULL,
    unit_code INTEGER NOT NULL,
    variable_key TEXT NOT NULL,
    value REAL,
    sampled_at INTEGER NOT NULL,
    flags INTEGER NOT NULL,
    processing_counter INTEGER NOT NULL,
    archive_counter INTEGER NOT NULL,
    -- Legacy acquisition calls offset 17 init_arch and uses it as POS_AR.
    archive_position INTEGER NOT NULL,
    -- VS01C02 ALARM/display mode; the old C++ field name is c_pos.
    alarm INTEGER NOT NULL,
    diagram_value REAL
);

CREATE TABLE IF NOT EXISTS runtime_discrete_current (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    tag_key TEXT NOT NULL,
    shop_code INTEGER NOT NULL,
    unit_code INTEGER NOT NULL,
    variable_key TEXT NOT NULL,
    value INTEGER NOT NULL,
    sampled_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS runtime_report_current (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    tag_key TEXT NOT NULL,
    shop_code INTEGER NOT NULL,
    unit_code INTEGER NOT NULL,
    variable_key TEXT NOT NULL,
    value REAL,
    sampled_at INTEGER NOT NULL,
    flags INTEGER NOT NULL,
    processing_counter INTEGER NOT NULL,
    archive_counter INTEGER NOT NULL,
    average_count INTEGER NOT NULL,
    archive_position INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS runtime_archive (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    tag_key TEXT NOT NULL,
    shop_code INTEGER NOT NULL,
    unit_code INTEGER NOT NULL,
    variable_key TEXT NOT NULL,
    value REAL,
    sampled_at INTEGER NOT NULL,
    flags INTEGER NOT NULL,
    archive_position INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS runtime_shift_reports (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    year INTEGER NOT NULL,
    month INTEGER NOT NULL,
    day INTEGER NOT NULL,
    shift INTEGER NOT NULL,
    shop_code INTEGER NOT NULL,
    unit_code INTEGER NOT NULL,
    variable_key TEXT NOT NULL,
    value REAL
);

CREATE TABLE IF NOT EXISTS runtime_messages (
    record_id INTEGER PRIMARY KEY REFERENCES legacy_records(record_id),
    sequence INTEGER NOT NULL,
    directive INTEGER NOT NULL,
    message TEXT NOT NULL,
    message_type TEXT NOT NULL
);

-- Native runtime tables. These are used by the C++ demo and are intentionally
-- separate from the immutable legacy-record audit tables above.
CREATE TABLE IF NOT EXISTS tags (
    code TEXT PRIMARY KEY,
    name TEXT NOT NULL,
    legacy_key TEXT,
    low_limit REAL NOT NULL,
    high_limit REAL NOT NULL,
    discrete INTEGER NOT NULL DEFAULT 0,
    alarm_when_on INTEGER NOT NULL DEFAULT 0,
    map_source TEXT NOT NULL DEFAULT 'demo'
);

CREATE TABLE IF NOT EXISTS current_values (
    tag_code TEXT PRIMARY KEY REFERENCES tags(code) ON UPDATE CASCADE,
    value REAL NOT NULL,
    low_limit REAL NOT NULL,
    high_limit REAL NOT NULL,
    discrete INTEGER NOT NULL,
    alarm INTEGER NOT NULL,
    simulation_time REAL NOT NULL,
    sampled_at REAL NOT NULL
);

CREATE TABLE IF NOT EXISTS archive_values (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    tag_code TEXT NOT NULL REFERENCES tags(code) ON UPDATE CASCADE,
    value REAL NOT NULL,
    alarm INTEGER NOT NULL,
    simulation_time REAL NOT NULL,
    sampled_at REAL NOT NULL
);

-- Processing configuration is native and editable. Active limits are NULL
-- when unset; legacy values and their configured flags remain audit data.
CREATE TABLE IF NOT EXISTS processing_profiles (
    tag_code TEXT PRIMARY KEY REFERENCES tags(code) ON UPDATE CASCADE ON DELETE CASCADE,
    legacy_key TEXT NOT NULL,
    enabled INTEGER NOT NULL DEFAULT 1,
    lbk REAL NOT NULL, hbk REAL NOT NULL,
    lbe REAL NOT NULL, hbe REAL NOT NULL,
    bkb REAL NOT NULL, bkc REAL NOT NULL, bkd REAL NOT NULL, bke REAL NOT NULL,
    k_ftr REAL NOT NULL,
    validity_low REAL, validity_high REAL,
    regulation_low REAL, regulation_high REAL,
    rate_low REAL, rate_high REAL,
    legacy_lbc REAL, legacy_hbc REAL, legacy_lrb REAL, legacy_hrb REAL,
    legacy_lsb REAL, legacy_hsb REAL,
    legacy_lbc_configured INTEGER NOT NULL DEFAULT 0,
    legacy_hbc_configured INTEGER NOT NULL DEFAULT 0,
    legacy_lrb_configured INTEGER NOT NULL DEFAULT 0,
    legacy_hrb_configured INTEGER NOT NULL DEFAULT 0,
    legacy_lsb_configured INTEGER NOT NULL DEFAULT 0,
    legacy_hsb_configured INTEGER NOT NULL DEFAULT 0,
    setpoint_source TEXT NOT NULL DEFAULT 'demo'
);

CREATE TABLE IF NOT EXISTS computed_profiles (
    report_code TEXT PRIMARY KEY,
    legacy_key TEXT NOT NULL UNIQUE,
    base_tag_code TEXT NOT NULL REFERENCES tags(code) ON UPDATE CASCADE,
    mode TEXT NOT NULL CHECK (mode IN ('average', 'integral')),
    legacy_flags INTEGER NOT NULL,
    enabled INTEGER NOT NULL DEFAULT 1,
    archive_enabled INTEGER NOT NULL DEFAULT 0,
    count_max INTEGER NOT NULL DEFAULT 1,
    archive_max INTEGER NOT NULL DEFAULT 1,
    archive_depth INTEGER NOT NULL DEFAULT 0,
    regulation_low REAL,
    regulation_high REAL
);

CREATE TABLE IF NOT EXISTS processing_samples (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    tag_code TEXT NOT NULL REFERENCES tags(code) ON UPDATE CASCADE ON DELETE CASCADE,
    raw_value REAL NOT NULL,
    filtered_value REAL NOT NULL,
    value REAL NOT NULL,
    simulation_time REAL NOT NULL,
    sampled_at REAL NOT NULL,
    processing_valid INTEGER NOT NULL,
    validity_alarm INTEGER NOT NULL,
    regulation_alarm INTEGER NOT NULL,
    rate_alarm INTEGER NOT NULL,
    error TEXT NOT NULL DEFAULT ''
);

CREATE INDEX IF NOT EXISTS processing_samples_tag_time
    ON processing_samples(tag_code, sampled_at, id);

CREATE TABLE IF NOT EXISTS shift_schedule (
    slot INTEGER PRIMARY KEY CHECK (slot > 0),
    start_minute INTEGER NOT NULL,
    end_minute INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS processing_settings (
    key TEXT PRIMARY KEY,
    value TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS shift_reports (
    report_code TEXT NOT NULL REFERENCES computed_profiles(report_code) ON UPDATE CASCADE,
    legacy_key TEXT NOT NULL,
    year INTEGER NOT NULL,
    month INTEGER NOT NULL,
    day INTEGER NOT NULL,
    shift INTEGER NOT NULL,
    start_minute INTEGER NOT NULL,
    end_minute INTEGER NOT NULL,
    value REAL NOT NULL,
    sample_count INTEGER NOT NULL,
    period_start INTEGER NOT NULL,
    period_end INTEGER NOT NULL,
    PRIMARY KEY (report_code, year, month, day, shift)
);

CREATE INDEX IF NOT EXISTS shift_reports_period
    ON shift_reports(period_end, report_code);

CREATE INDEX IF NOT EXISTS archive_values_tag_time
    ON archive_values(tag_code, sampled_at, id);
CREATE INDEX IF NOT EXISTS mimic_elements_slide
    ON config_mimic_elements(slide_code, record_id);
CREATE INDEX IF NOT EXISTS legacy_records_source
    ON legacy_records(source_file, record_index);

PRAGMA user_version = 3;
