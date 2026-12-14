#!/usr/bin/env node
/**
 * Jump Desktop CN - Background Localization Daemon & Auto-Injector
 *
 * Mirrors the architecture of antigravity-tokens-hud-cn:
 * - Zero modification to official JumpClient.exe or installation directory.
 * - Starts first as an independent background daemon, monitors JumpClient.exe
 *   processes, and automatically injects jumpdesktop_zh.dll when detected.
 * - Also supports direct CLI commands:
 *     node index.js                  -> run background watcher daemon
 *     node index.js --launch [args]  -> ensure daemon + suspended-launch & inject JumpClient.exe
 *     node index.js --toggle         -> toggle Chinese / English live (hot-reloads running UI)
 *     node index.js --status         -> print daemon & JumpClient injection status
 */

const fs = require("fs");
const path = require("path");
const { execFile, spawn } = require("child_process");

const BASE_DIR = __dirname;
const CONFIG_PATH = path.join(BASE_DIR, "config.json");
const DICT_PATH = path.join(BASE_DIR, "i18n_zh.json");
const LOG_PATH = path.join(BASE_DIR, "daemon.log");
const PID_PATH = path.join(BASE_DIR, "daemon.pid");

function resolveBin(name) {
  const inBase = path.join(BASE_DIR, name);
  if (fs.existsSync(inBase)) return inBase;
  const inDist = path.join(BASE_DIR, "dist", name);
  if (fs.existsSync(inDist)) return inDist;
  return inBase;
}

const DLL_PATH = resolveBin("jumpdesktop_zh.dll");
const INJECTOR_PATH = resolveBin("injector.exe");

function nowStr() {
  const d = new Date();
  const pad = (n, w = 2) => String(n).padStart(w, "0");
  return `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())} ${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}`;
}

function log(msg) {
  const line = `[${nowStr()}] ${msg}`;
  try {
    fs.appendFileSync(LOG_PATH, line + "\r\n", "utf8");
  } catch (_) {}
  if (process.stdout.isTTY) {
    console.log(line);
  }
}

function loadConfig() {
  const defaults = {
    enabled: true,
    logUntranslated: false,
    pollIntervalMs: 1200,
    jumpClientPath: ""
  };
  try {
    if (fs.existsSync(CONFIG_PATH)) {
      const parsed = JSON.parse(fs.readFileSync(CONFIG_PATH, "utf8"));
      return { ...defaults, ...parsed };
    }
  } catch (_) {}
  return defaults;
}

function saveConfig(cfg) {
  fs.writeFileSync(CONFIG_PATH, JSON.stringify(cfg, null, 2) + "\n", "utf8");
}

function execFileAsync(file, args, timeoutMs = 10000) {
  return new Promise((resolve) => {
    execFile(file, args, { windowsHide: true, timeout: timeoutMs }, (err, stdout, stderr) => {
      resolve({
        code: err ? (typeof err.code === "number" ? err.code : 1) : 0,
        stdout: String(stdout || "").trim(),
        stderr: String(stderr || "").trim()
      });
    });
  });
}

async function detectJumpClientPath(cfg) {
  if (cfg.jumpClientPath && fs.existsSync(cfg.jumpClientPath)) {
    return cfg.jumpClientPath;
  }

  // 1. Check registry (Uninstall / URL protocol handler)
  const psScript = [
    "$p = $null;",
    "$reg = Get-ItemProperty 'HKLM:\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\*','HKLM:\\SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\*','HKCU:\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\*' -ErrorAction SilentlyContinue | Where-Object { $_.DisplayName -eq 'Jump Desktop' -and $_.InstallLocation } | Select-Object -First 1;",
    "if ($reg) { $cand = Join-Path $reg.InstallLocation 'JumpClient.exe'; if (Test-Path $cand) { $p = $cand } }",
    "if (-not $p) { $proto = (Get-ItemProperty 'HKCU:\\SOFTWARE\\Classes\\jump\\shell\\open\\command' -ErrorAction SilentlyContinue).'(default)'; if ($proto -match '([A-Za-z]:\\\\[^\"\\r\\n]+JumpClient\\.exe)') { if (Test-Path $matches[1]) { $p = $matches[1] } } }",
    "if ($p) { Write-Output $p }"
  ].join(" ");
  const res = await execFileAsync("powershell.exe", ["-NoProfile", "-Command", psScript], 5000);
  if (res.stdout && fs.existsSync(res.stdout)) {
    return res.stdout;
  }

  // 2. Fallback common locations across drives
  const candidates = [
    "C:\\Program Files\\Phase Five Systems\\Jump Desktop\\JumpClient.exe",
    "C:\\Program Files (x86)\\Phase Five Systems\\Jump Desktop\\JumpClient.exe",
    "D:\\Programs\\Phase Five Systems\\Jump Desktop\\JumpClient.exe",
    "D:\\Program Files\\Phase Five Systems\\Jump Desktop\\JumpClient.exe",
    path.join(process.env.LOCALAPPDATA || "", "Programs", "Jump Desktop", "JumpClient.exe")
  ];
  for (const c of candidates) {
    if (c && fs.existsSync(c)) return c;
  }
  return "";
}

async function listJumpClientPids() {
  const res = await execFileAsync("tasklist.exe", ["/FI", "IMAGENAME eq JumpClient.exe", "/FO", "CSV", "/NH"], 5000);
  if (res.code !== 0 || !res.stdout) return [];
  const pids = [];
  for (const rawLine of res.stdout.split(/\r?\n/)) {
    const line = rawLine.trim();
    if (!line.startsWith("\"JumpClient.exe\"")) continue;
    const cols = line.split("\",\"").map((s) => s.replace(/^"|"$/g, ""));
    const pid = Number(cols[1]);
    if (Number.isInteger(pid) && pid > 0) {
      pids.push(pid);
    }
  }
  return pids;
}

const injectedPids = new Set();

async function scanAndInjectOnce() {
  if (!fs.existsSync(DLL_PATH) || !fs.existsSync(INJECTOR_PATH)) {
    return;
  }
  const pids = await listJumpClientPids();
  const aliveSet = new Set(pids);

  for (const oldPid of Array.from(injectedPids)) {
    if (!aliveSet.has(oldPid)) injectedPids.delete(oldPid);
  }

  for (const pid of pids) {
    if (injectedPids.has(pid)) continue;
    const res = await execFileAsync(INJECTOR_PATH, ["--attach", String(pid), DLL_PATH], 15000);
    if (res.code === 0) {
      injectedPids.add(pid);
      log(`Attached to JumpClient.exe (PID ${pid}): ${res.stdout}`);
    } else {
      log(`Failed to attach PID ${pid}: ${res.stderr || res.stdout}`);
    }
  }
}

async function runLaunchCommand(extraArgs) {
  const cfg = loadConfig();
  const exePath = await detectJumpClientPath(cfg);
  if (!exePath) {
    console.error("[ERROR] JumpClient.exe not found. Please set jumpClientPath in config.json.");
    process.exit(1);
  }
  if (!fs.existsSync(DLL_PATH) || !fs.existsSync(INJECTOR_PATH)) {
    console.error("[ERROR] Missing jumpdesktop_zh.dll or injector.exe.");
    process.exit(1);
  }

  // Ensure background daemon is running first
  try {
    let daemonAlive = false;
    if (fs.existsSync(PID_PATH)) {
      const oldPid = Number(fs.readFileSync(PID_PATH, "utf8").trim());
      if (oldPid > 0) {
        try {
          process.kill(oldPid, 0);
          daemonAlive = true;
        } catch (_) {}
      }
    }
    if (!daemonAlive) {
      const child = spawn(process.execPath, [__filename], {
        detached: true,
        stdio: "ignore",
        windowsHide: true
      });
      child.unref();
    }
  } catch (_) {}

  const args = ["--launch", exePath, DLL_PATH];
  if (extraArgs.length > 0) {
    args.push("--", ...extraArgs);
  }
  const res = await execFileAsync(INJECTOR_PATH, args, 15000);
  if (res.code === 0) {
    log(`Suspended-launch injected: ${res.stdout}`);
    console.log(res.stdout);
    process.exit(0);
  } else {
    log(`Suspended-launch failed: ${res.stderr}`);
    console.error(res.stderr || "Launch failed");
    process.exit(res.code || 1);
  }
}

async function runToggleCommand() {
  const cfg = loadConfig();
  cfg.enabled = !cfg.enabled;
  saveConfig(cfg);
  const state = cfg.enabled ? "中文 (Chinese ON)" : "English (Original UI)";
  console.log(`Jump Desktop CN language toggled -> ${state}`);
  console.log("Running Jump Desktop windows will auto-refresh within ~1.5 seconds.");
}

async function runStatusCommand() {
  const cfg = loadConfig();
  const exePath = await detectJumpClientPath(cfg);
  let daemonPid = null;
  if (fs.existsSync(PID_PATH)) {
    const p = Number(fs.readFileSync(PID_PATH, "utf8").trim());
    try {
      process.kill(p, 0);
      daemonPid = p;
    } catch (_) {}
  }
  const pids = await listJumpClientPids();
  console.log("Jump Desktop CN Status");
  console.log("  Mode:           ", cfg.enabled ? "Chinese (zh-CN)" : "English (Disabled)");
  console.log("  Daemon:         ", daemonPid ? `Running (PID ${daemonPid})` : "Stopped");
  console.log("  JumpClient.exe: ", exePath || "Not found");
  console.log("  DLL Engine:     ", fs.existsSync(DLL_PATH) ? DLL_PATH : "Missing");
  console.log("  Dictionary:     ", fs.existsSync(DICT_PATH) ? DICT_PATH : "Missing");
  if (pids.length === 0) {
    console.log("  Active Process:  None");
  } else {
    for (const pid of pids) {
      const st = await execFileAsync(INJECTOR_PATH, ["--status", String(pid)], 5000);
      console.log(`  Active Process:  PID ${pid} -> ${st.stdout || "UNKNOWN"}`);
    }
  }
}

async function runDaemon() {
  // Singleton guard via PID file
  if (fs.existsSync(PID_PATH)) {
    const prevPid = Number(fs.readFileSync(PID_PATH, "utf8").trim());
    if (prevPid > 0 && prevPid !== process.pid) {
      try {
        process.kill(prevPid, 0);
        // Existing daemon already alive
        process.exit(0);
      } catch (_) {}
    }
  }
  try {
    fs.writeFileSync(PID_PATH, String(process.pid), "utf8");
  } catch (_) {}

  const cleanup = () => {
    try {
      if (fs.existsSync(PID_PATH) && Number(fs.readFileSync(PID_PATH, "utf8").trim()) === process.pid) {
        fs.unlinkSync(PID_PATH);
      }
    } catch (_) {}
    process.exit(0);
  };
  process.on("SIGINT", cleanup);
  process.on("SIGTERM", cleanup);

  const cfg = loadConfig();
  const intervalMs = Math.max(500, Number(cfg.pollIntervalMs) || 1200);
  log(`Jump Desktop CN daemon started (PID ${process.pid}, poll=${intervalMs}ms, dll=${DLL_PATH})`);

  let scanning = false;
  const tick = async () => {
    if (scanning) return;
    scanning = true;
    try {
      await scanAndInjectOnce();
    } catch (e) {
      log(`Scan error: ${e.message}`);
    } finally {
      scanning = false;
    }
  };

  await tick();
  setInterval(tick, intervalMs);
}

(async () => {
  const argv = process.argv.slice(2);
  if (argv[0] === "--launch") {
    await runLaunchCommand(argv.slice(1));
  } else if (argv[0] === "--toggle") {
    await runToggleCommand();
  } else if (argv[0] === "--status") {
    await runStatusCommand();
  } else {
    await runDaemon();
  }
})();
