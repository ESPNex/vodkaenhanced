//! AegisDX Video Budget Broker support.
//!
//! The launcher manages `aegisdx.ini` next to the game executable. The proxy
//! adjusts the DXGI budget automatically — it tracks the real budget (which
//! already reflects what the NVIDIA driver, DWM and other apps actually use)
//! and reports about 9% more, with a hard extra limit of `cap_mb`. The INI
//! holds the log switch plus two power-user overrides.

use std::fs;
use std::path::Path;

use anyhow::{bail, Context, Result};
use serde::{Deserialize, Serialize};

use crate::settings;

pub const DLL: &str = "dxgi.dll";
pub const INI: &str = "aegisdx.ini";

fn default_mode() -> String {
    "auto".to_string()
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
    /// auto | off — power-user override, preserved round-trip.
    pub mode: String,
    /// Hard limit on the automatic headroom, in MB.
    pub cap_mb: u32,
    /// Write aegisdx.log next to the DLL.
    pub log: bool,
}

impl Default for AegisDx {
    fn default() -> Self {
        Self {
            dll: false,
            ini: false,
            mode: default_mode(),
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
        "auto" | "off" => {}
        other => bail!("Unknown AegisDX mode '{other}'"),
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
    out.push_str(";  The video memory budget adapts automatically to what is\r\n");
    out.push_str(";  really in use (NVIDIA driver, DWM, other apps): the game\r\n");
    out.push_str(";  sees about 9% more than the real budget, up to a hard\r\n");
    out.push_str(";  extra limit of cap_mb.\r\n");
    out.push_str("; ============================================================\r\n");
    out.push_str("\r\n");
    out.push_str("; mode: auto (default) = automatic budget | off = pass-through\r\n");
    out.push_str(&format!("mode={}\r\n", state.mode));
    out.push_str("\r\n");
    out.push_str("; Hard limit on the automatic headroom (MB).\r\n");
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
    if state.ini {
        let parsed = parse(&settings::read_optional(&dir.join(INI))?);
        state.mode = parsed.mode;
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
    Ok(state)
}
