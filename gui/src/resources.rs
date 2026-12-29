use std::path::{Path, PathBuf};

fn app_bundle_data_dir(executable: &Path) -> Option<PathBuf> {
    let macos_dir = executable.parent()?;
    if macos_dir.file_name()? != "MacOS" {
        return None;
    }
    let contents_dir = macos_dir.parent()?;
    if contents_dir.file_name()? != "Contents" {
        return None;
    }
    Some(contents_dir.join("Resources").join("data"))
}

fn is_data_dir(candidate: &Path) -> bool {
    candidate.join("slides").is_dir() && candidate.join("asodu.db").is_file()
}

fn development_data_dir(executable: &Path) -> Option<PathBuf> {
    executable
        .ancestors()
        .map(|ancestor| ancestor.join("data"))
        .find(|candidate| is_data_dir(candidate))
}

pub fn data_dir() -> PathBuf {
    if let Some(directory) = std::env::var_os("ASODU_DATA_DIR") {
        return PathBuf::from(directory);
    }
    if let Ok(executable) = std::env::current_exe() {
        if let Some(directory) = app_bundle_data_dir(&executable)
            && directory.is_dir()
        {
            return directory;
        }
        if let Some(directory) = development_data_dir(&executable) {
            return directory;
        }
    }
    PathBuf::from("data")
}

fn writable_database_path(override_: Option<std::ffi::OsString>) -> Result<PathBuf, String> {
    override_
        .filter(|value| !value.is_empty())
        .map(PathBuf::from)
        .ok_or_else(|| {
            "ASODU_DB must name a writable database copy; the canonical data/asodu.db is read-only input. Use the packaged launcher or set ASODU_DB explicitly.".to_string()
        })
}

pub fn database_path() -> Result<PathBuf, String> {
    writable_database_path(std::env::var_os("ASODU_DB"))
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    #[test]
    fn resolves_app_bundle_resources_relative_to_the_executable() {
        let executable = Path::new("/Applications/ASODU Port.app/Contents/MacOS/asodu-gpui");
        assert_eq!(
            app_bundle_data_dir(executable),
            Some(PathBuf::from(
                "/Applications/ASODU Port.app/Contents/Resources/data"
            ))
        );
        assert_eq!(app_bundle_data_dir(Path::new("/tmp/asodu-gpui")), None);
    }

    #[test]
    fn discovers_development_data_without_a_compile_time_checkout_path() {
        let root = std::env::temp_dir().join(format!("asodu-resources-{}", std::process::id()));
        let data = root.join("data");
        fs::create_dir_all(data.join("slides")).expect("create fixture");
        fs::write(data.join("asodu.db"), b"fixture").expect("write fixture");
        let executable = root.join("target/debug/asodu-gpui");
        assert_eq!(development_data_dir(&executable), Some(data.clone()));
        fs::remove_dir_all(root).expect("remove fixture");
    }

    #[test]
    fn requires_an_explicit_writable_database_copy() {
        assert!(writable_database_path(None).is_err());
        assert_eq!(
            writable_database_path(Some("/tmp/asodu-test.db".into())).expect("override"),
            PathBuf::from("/tmp/asodu-test.db")
        );
    }
}
