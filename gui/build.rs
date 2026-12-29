fn main() {
    let sources = [
        "../src/database.cpp",
        "../src/runtime_repository.cpp",
        "../src/legacy_repository.cpp",
        "../src/mimic_model.cpp",
        "../src/emulator.cpp",
        "../src/processing.cpp",
        "../src/processing_repository.cpp",
        "../src/shift_repository.cpp",
        "../src/demo_runtime.cpp",
        "../src/gui_backend.cpp",
        "../src/ffi/demo_ffi.cpp",
    ];
    for source in sources {
        println!("cargo:rerun-if-changed={source}");
    }
    for header in [
        "../src/channel.h",
        "../src/database.h",
        "../src/demo_runtime.h",
        "../src/emulator.h",
        "../src/gui_backend.h",
        "../src/legacy_repository.h",
        "../src/mimic_model.h",
        "../src/processing.h",
        "../src/processing_repository.h",
        "../src/runtime_repository.h",
        "../src/shift_repository.h",
        "../src/ffi/demo_ffi.h",
    ] {
        println!("cargo:rerun-if-changed={header}");
    }

    let mut build = cc::Build::new();
    build
        .cpp(true)
        .std("c++20")
        .include("../src")
        .files(sources)
        .flag_if_supported("-Wall")
        .flag_if_supported("-Wextra");
    build.compile("asodu_native");

    println!("cargo:rustc-link-lib=dylib=sqlite3");
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref() != Ok("windows") {
        println!("cargo:rustc-link-lib=dylib=c++");
    }
}
