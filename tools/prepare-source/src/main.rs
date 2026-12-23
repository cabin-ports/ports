//! Usage: prepare-source PORT CACHE NEW_DIRECTORY
//!
//! Writes the source package of a port: what Cabin rebuilds from the
//! port and the upstream archive it pins, without the declarations and
//! patches that rebuilt it.  CACHE is the artifact cache the archive is
//! read from, or downloaded to with `curl` when missing.  Runs nothing
//! of the port's.

use std::{
    env,
    error::Error,
    fs,
    path::{Path, PathBuf},
    process::Command,
};

use cabin_artifact::{cache::ArtifactCache, recipe::Recipe};
use toml_edit::DocumentMut;

type Result<T> = std::result::Result<T, Box<dyn Error>>;

fn main() -> Result<()> {
    let [port, cache, out] = env::args_os()
        .skip(1)
        .map(PathBuf::from)
        .collect::<Vec<_>>()
        .try_into()
        .map_err(|_| "usage: prepare-source PORT CACHE NEW_DIRECTORY")?;
    prepare(&port, &ArtifactCache::new(cache), &out)
}

fn prepare(port: &Path, cache: &ArtifactCache, out: &Path) -> Result<()> {
    let recipe = Recipe::load(port)?;
    let upstream = recipe.upstream();
    let archive = cache.upstream_path(upstream);
    if !archive.exists() {
        // `rebuild` checks its checksum.
        let status = Command::new("curl")
            .args([
                "-gsSfL",
                "--proto",
                "=https",
                "--retry",
                "5",
                "--max-time",
                "600",
                "--create-dirs",
                "-o",
            ])
            .arg(&archive)
            .arg(upstream.url().as_str())
            .status()?;
        if !status.success() {
            return Err(format!("cannot download {}: {status}", upstream.url().as_str()).into());
        }
    }
    fs::create_dir(out)?;
    recipe.rebuild(&archive, out)?;
    for patch in upstream.patches() {
        fs::remove_file(out.join(patch))?;
    }
    // Upstream may ship files of its own there.
    let _ = fs::remove_dir(out.join("patches"));

    let path = out.join("cabin.toml");
    let before = fs::read_to_string(&path)?;
    let mut manifest = before.parse::<DocumentMut>()?;
    let package = manifest["package"]
        .as_table_mut()
        .ok_or("[package] is not a table")?;
    package.remove("upstream");
    if let Some(include) = package
        .get_mut("include")
        .and_then(|item| item.as_array_mut())
    {
        // `rebuild` found them all; the patches are gone since.
        include.retain(|entry| out.join(entry.as_str().unwrap_or_default()).exists());
    }
    let after = manifest.to_string();
    for line in before.lines() {
        if line.trim_start().starts_with('#') && !after.contains(line) {
            eprintln!("comment not kept: {line}");
        }
    }
    fs::write(path, after)?;
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use cabin_core::Checksum;
    use cabin_package::archive::{PackageFile, build_zip};

    /// A port whose archive holds `src/sample.c` and what `extra` names,
    /// and whose `include` ends with `entry`.
    fn port(dir: &Path, extra: &[&str], entry: &str) -> Result<ArtifactCache> {
        let mut files = Vec::new();
        for (number, name) in ["src/sample.c", "template"].iter().chain(extra).enumerate() {
            let file = dir.join(format!("file-{number}"));
            fs::write(&file, "int result = 41;\n")?;
            files.push(PackageFile {
                rel_path: format!("sample/{name}"),
                abs_path: file,
            });
        }
        let archive = build_zip(&files, None)?;
        let pin = Checksum::of_bytes(&archive);
        fs::create_dir_all(dir.join("patches"))?;
        fs::write(
            dir.join("patches/fix.patch"),
            "--- a/src/sample.c\n+++ b/src/sample.c\n@@ -1 +1 @@\n-int result = 41;\n+int result = 42;\n",
        )?;
        fs::write(
            dir.join("cabin.toml"),
            format!(
                r#"[package.upstream]
url = "https://example.org/sample.zip"
checksum = "{}"
format = "zip"
strip-prefix = "sample"
# Why the patch exists.
patches = ["patches/fix.patch"]

[[package.upstream.copy]]
from = "template"
to = "config.h"
[package]
name = "cabin-ports/sample"
version = "1.0.0"
license = "MIT"
# Why only these files ship.
include = ["src/sample.c", "config.h", "{entry}"]
"#,
                pin.as_str()
            ),
        )?;
        let cache = ArtifactCache::new(dir.join("cache"));
        let cached = cache.upstream_path(Recipe::load(dir)?.upstream());
        fs::create_dir_all(cached.parent().ok_or("no parent")?)?;
        fs::write(cached, archive)?;
        Ok(cache)
    }

    #[test]
    fn keeps_the_sources_and_drops_what_rebuilt_them() -> Result<()> {
        for entry in ["patches", "patches/fix.patch"] {
            let dir = tempfile::tempdir()?;
            let out = dir.path().join("out");
            prepare(dir.path(), &port(dir.path(), &[], entry)?, &out)?;
            assert_eq!(
                fs::read_to_string(out.join("cabin.toml"))?,
                r#"[package]
name = "cabin-ports/sample"
version = "1.0.0"
license = "MIT"
# Why only these files ship.
include = ["src/sample.c", "config.h"]
"#
            );
            assert_eq!(
                fs::read_to_string(out.join("src/sample.c"))?,
                "int result = 42;\n"
            );
            assert!(out.join("config.h").is_file());
            assert_eq!(fs::read_dir(&out)?.count(), 3);
        }
        Ok(())
    }

    #[test]
    fn keeps_upstreams_own_patches_directory() -> Result<()> {
        let dir = tempfile::tempdir()?;
        let out = dir.path().join("out");
        let cache = port(dir.path(), &["patches/README"], "patches")?;
        prepare(dir.path(), &cache, &out)?;
        assert!(out.join("patches/README").is_file());
        assert!(!out.join("patches/fix.patch").exists());
        assert!(fs::read_to_string(out.join("cabin.toml"))?.contains(r#""config.h", "patches"]"#));
        Ok(())
    }
}
