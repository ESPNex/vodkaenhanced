//! AegisDX Video Budget Broker support.
//!
//! The launcher manages `aegisdx.ini` and the `dxgi.dll` proxy next to the game
//! executable. The proxy overrides the DXGI video memory budget seen by the
//! game; the INI controls the override. Values above the real budget are
//! overflowed by WDDM into shared system memory (possible micro-stutter, but no
//! rejected allocations).

use std::fs;
use std::path::{Path, PathBuf};

use anyhow::{bail, Context, Result};
use serde::{Deserialize, Serialize};

use crate::settings;

pub const DLL: &str = "dxgi.dll";
pub const INI: &str = "aegisdx.ini";
pub const LOG: &str = "aegisdx.log";

fn default_mode() -> String {
    "absolute".to_string()
}

fn default_budget_gb() -> f64 {
    5.5
}

fn default_boost_mb() -> u32 {
    256
}

fn default_cap_mb() -> u32 {
    768
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase", default)]
pub struct AegisDx {
    /// dxgi.dll is present next to the game executable.
    pub dll: bool,
    /// aegisdx.ini is present next to the game executable.
    pub ini: bool,
    /// A copy of dxgi.dll ships beside the launcher and can be installed.
    pub bundled: bool,
    /// absolute | boost | off
    pub mode: String,
    /// Forced budget in GB (mode=absolute).
    pub budget_gb: f64,
    /// Forced budget in MB; 0 falls back to budget_gb (mode=absolute).
    pub budget_mb: u32,
    /// Added to the real budget (mode=boost).
    pub boost_mb: u32,
    /// Maximum overshoot above the real budget, in MB.
    pub cap_mb: u32,
    /// Write aegisdx.log next to the DLL.
    pub log: bool,
}

impl Default for AegisDx {
    fn default() -> Self {
        Self {
            dll: false,
            ini: false,
            bundled: false,
            mode: default_mode(),
            budget_gb: default_budget_gb(),
            budget_mb: 0,
            boost_mb: default_boost_mb(),
            cap_mb: default_cap_mb(),
            log: true,
        }
    }
}

fn exe_dir(larp_exe: &Path) -> Result<&Path> {
    larp_exe
        .parent()
        .context("The game executable path has no parent directory")
}

fn bundled_dll() -> Option<PathBuf> {
    let exe = std::env::current_exe().ok()?;
    let dll = exe.parent()?.join("aegisdx").join(DLL);
    dll.is_file().then_some(dll)
}

fn parse(text: &str) -> AegisDx {
    let mut state = AegisDx::default();
    for line in text.lines() {
        let line = line.trim();
        if line.is_empty() || line.starts_with([';', '#', '[']) {
            continue;
        }
        let Some((key, value)) = line.split_once('=') else {
            continue;
        };
        let (key, value) = (key.trim(), value.trim());
        match key {
            "mode" => state.mode = value.to_ascii_lowercase(),
            "budget_gb" => {
                if let Ok(parsed) = value.parse() {
                    state.budget_gb = parsed;
                }
            }
            "budget_mb" => {
                if let Ok(parsed) = value.parse() {
                    state.budget_mb = parsed;
                }
            }
            "boost_mb" => {
                if let Ok(parsed) = value.parse() {
                    state.boost_mb = parsed;
                }
            }
            "cap_mb" => {
                if let Ok(parsed) = value.parse() {
                    state.cap_mb = parsed;
                }
            }
            "log" => state.log = matches!(value, "1" | "true" | "on"),
            _ => {}
        }
    }
    state
}

fn validate(state: &AegisDx) -> Result<()> {
    match state.mode.as_str() {
        "absolute" | "boost" | "off" => {}
        other => bail!("Unknown AegisDX mode '{other}'"),
    }
    if !(1.0..=32.0).contains(&state.budget_gb) {
        bail!("Forced budget must be between 1 and 32 GB");
    }
    if state.budget_mb != 0 && !(256..=65_536).contains(&state.budget_mb) {
        bail!("Forced budget must be between 256 and 65536 MB");
    }
    if !(32..=4096).contains(&state.boost_mb) {
        bail!("Budget boost must be between 32 and 4096 MB");
    }
    if state.cap_mb > 4096 {
        bail!("Safety cap must be at most 4096 MB");
    }
    Ok(())
}

/// Canonical INI written by the launcher. Comments are English; the launcher
/// interface itself is localized in every supported language.
fn render(state: &AegisDx) -> String {
    let mut out = String::new();
    out.push_str("[budget]\r\n");
    out.push_str("; ============================================================\r\n");
    out.push_str(";  AegisDX - Video Budget Broker\r\n");
    out.push_str(";  Overrides the DXGI video memory budget seen by the game.\r\n");
    out.push_str(";\r\n");
    out.push_str(";  Budget forced above the real value is overflowed by WDDM into\r\n");
    out.push_str(";  shared system memory (possible micro-stutter; no rejected\r\n");
    out.push_str(";  allocations). The real budget itself is fixed by Windows.\r\n");
    out.push_str("; ============================================================\r\n");
    out.push_str("\r\n");
    out.push_str("; mode:\r\n");
    out.push_str(";   absolute = force an exact budget (budget_gb / budget_mb)\r\n");
    out.push_str(";   boost    = real budget + boost_mb\r\n");
    out.push_str(";   off      = pass-through, no override\r\n");
    out.push_str(&format!("mode={}\r\n", state.mode));
    out.push_str("\r\n");
    out.push_str("; Forced budget (mode=absolute).\r\n");
    out.push_str("; budget_mb=0 falls back to budget_gb.\r\n");
    out.push_str(&format!("budget_gb={}\r\n", state.budget_gb));
    out.push_str(&format!("budget_mb={}\r\n", state.budget_mb));
    out.push_str("\r\n");
    out.push_str("; Used with mode=boost (default: +256 MB)\r\n");
    out.push_str(&format!("boost_mb={}\r\n", state.boost_mb));
    out.push_str("\r\n");
    out.push_str("; Safety: maximum overshoot above the real budget.\r\n");
    out.push_str("; Above ~768 MB the stutter/TDR risk grows sharply.\r\n");
    out.push_str(&format!("cap_mb={}\r\n", state.cap_mb));
    out.push_str("\r\n");
    out.push_str("; Log to aegisdx.log (1=on, 0=off)\r\n");
    out.push_str(&format!("log={}\r\n", u8::from(state.log)));
    out
}

pub fn load(larp_exe: &Path) -> Result<AegisDx> {
    let dir = exe_dir(larp_exe)?;
    let mut state = AegisDx::default();
    state.dll = dir.join(DLL).is_file();
    state.ini = dir.join(INI).is_file();
    state.bundled = bundled_dll().is_some();
    if state.ini {
        let parsed = parse(&settings::read_optional(&dir.join(INI))?);
        state.mode = parsed.mode;
        state.budget_gb = parsed.budget_gb;
        state.budget_mb = parsed.budget_mb;
        state.boost_mb = parsed.boost_mb;
        state.cap_mb = parsed.cap_mb;
        state.log = parsed.log;
    }
    Ok(state)
}

pub fn save(larp_exe: &Path, values: &AegisDx) -> Result<AegisDx> {
    validate(values)?;
    let dir = exe_dir(larp_exe)?;
    fs::create_dir_all(dir).with_context(|| format!("Creating {}", dir.display()))?;
    settings::atomic_write(&dir.join(INI), render(values).as_bytes())?;
    let mut state = values.clone();
    state.dll = dir.join(DLL).is_file();
    state.ini = true;
    state.bundled = bundled_dll().is_some();
    Ok(state)
}

pub fn install(larp_exe: &Path) -> Result<AegisDx> {
    let dir = exe_dir(larp_exe)?;
    let source = bundled_dll().context("AegisDX is not bundled with this build")?;
    fs::create_dir_all(dir).with_context(|| format!("Creating {}", dir.display()))?;
    fs::copy(&source, dir.join(DLL)).with_context(|| format!("Installing {DLL}"))?;
    if !dir.join(INI).is_file() {
        settings::atomic_write(&dir.join(INI), render(&AegisDx::default()).as_bytes())?;
    }
    load(larp_exe)
}

pub fn remove(larp_exe: &Path) -> Result<AegisDx> {
    let dir = exe_dir(larp_exe)?;
    for name in [DLL, INI, LOG] {
        let path = dir.join(name);
        if path.is_file() {
            fs::remove_file(&path).with_context(|| format!("Removing {name}"))?;
        }
    }
    load(larp_exe)
}
