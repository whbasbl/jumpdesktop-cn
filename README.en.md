# Jump Desktop CN

<p align="center">
  <a href="README.md">简体中文</a> | <strong>English</strong>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-0078D6?style=flat-square" alt="Platform" />
  <img src="https://img.shields.io/badge/Target-Jump%20Desktop%20(Qt5)-41CD52?style=flat-square" alt="Target" />
  <img src="https://img.shields.io/badge/Official%20Files-Zero%20Modification-brightgreen?style=flat-square" alt="Zero Modification" />
  <img src="https://img.shields.io/badge/License-MIT-blue?style=flat-square" alt="License" />
</p>

**Jump Desktop CN** is a **zero-modification, non-invasive runtime Simplified Chinese localization plugin** for **Jump Desktop on Windows** (Qt 5 x64).

It follows a **daemon-first, runtime-injection, external-dictionary** plugin architecture:
- **Zero Official File Modification**: Never patches or replaces `JumpClient.exe` or any official DLL. Preserves code signatures and survives official updates cleanly.
- **First-Frame Chinese, Zero Flicker**: Launching via the **"Jump Desktop 中文"** desktop shortcut ensures the background daemon is running, starts official `JumpClient.exe` in a suspended state, injects `jumpdesktop_zh.dll` before Qt initializes, and resumes execution—so every window renders in Chinese from the very first frame.
- **Automatic Background Hot-Injection**: While the lightweight daemon (`index.js`) runs in the background, even launching the original Jump Desktop icon, Start Menu entry, or a `jump://` protocol link will be detected and hot-injected automatically, followed by a thread-safe live Qt widget-tree sweep.
- **Live Bilingual Toggle (ZH / EN)**: Switch running Jump Desktop windows between Simplified Chinese and original English on the fly (~1.5s hot refresh, no restart needed).
- **External Hot-Reloadable JSON Dictionary**: All translations live in `i18n_zh.json` (exact matches, Qt contexts, and parameterized pattern rules). Edit & save to hot-reload without recompiling the DLL.
- **Self-Contained Native Engine**: `jumpdesktop_zh.dll` is statically linked and imports only built-in Windows libraries (`KERNEL32.dll`, `USER32.dll`, `msvcrt.dll`)—zero third-party runtime dependencies, zero network telemetry.

---

## Architecture

```text
  [Desktop Shortcut: Jump Desktop 中文]
                 │
                 ▼
       launch-jumpdesktop.vbs
        ├── 1. Ensure background daemon (index.js) is running first
        └── 2. Invoke injector.exe --launch
                  │
                  ▼
     CreateProcessW(CREATE_SUSPENDED) -> JumpClient.exe
                  │
                  ▼
     LoadLibraryW(jumpdesktop_zh.dll) ──► ResumeThread
                  │
                  ├── Layer 1: Qt5 Translation Layer IAT Hooks
                  │     JumpClient.exe / Qt5Widgets.dll / Qt5Gui.dll
                  │     (QCoreApplication::translate / QMetaObject::tr / QObject::tr)
                  │     Translates all .ui/tr() UI strings + built-in Qt dialogs & standard buttons
                  │
                  ├── Layer 2: Qt5 Widgets UI Setter IAT Hooks (41 hooks total)
                  │     Covers QLabel, QAbstractButton, QAction, QMenu, QMessageBox,
                  │     QComboBox, QTabWidget, QGroupBox, QLineEdit placeholders, QFileDialog, etc.
                  │     Never touches user input fields, remote hostnames, usernames, or clipboard
                  │
                  └── Layer 3: GUI-Thread-Safe Live Widget Sweep + Hot Reload
                        Sweeps QApplication::allWidgets() safely on Qt's main thread for
                        hot-injection, live i18n_zh.json edits, and instant ZH/EN toggling
```

---

## Requirements

- **OS**: Windows 10 / 11 (64-bit x64)
- **Target App**: Jump Desktop for Windows (Qt 5 x64; verified on `10.15.53.0` / Qt `5.15.16`)
- **Runtime**: [Node.js 18+](https://nodejs.org/) (auto-installed via `winget` if missing during setup)

---

## Quick Start

### Option 1: One-Line PowerShell Install (Recommended)

```powershell
irm https://raw.githubusercontent.com/whbasbl/jumpdesktop-cn/main/install.ps1 | iex
```

### Option 2: Clone & Install Locally

```powershell
git clone https://github.com/whbasbl/jumpdesktop-cn.git
cd jumpdesktop-cn
powershell -ExecutionPolicy Bypass -File .\install.ps1
```

The installer deploys files to `%USERPROFILE%\.jumpdesktop-cn`, auto-detects `JumpClient.exe`, creates the **"Jump Desktop 中文"** desktop shortcut, and starts the background daemon—without touching a single file in your official Jump Desktop directory.

---

## Usage

### 1. One-Click Chinese Launch (Recommended)
Double-click **"Jump Desktop 中文"** on your Desktop:
- Ensures the background daemon is active;
- Performs suspended-launch injection for zero-flicker, first-frame Chinese UI.

### 2. Daemon-First Auto-Injection
The background daemon (`index.js`) stays active silently (you can also start daemon-only mode via `wscript.exe "%USERPROFILE%\.jumpdesktop-cn\launch-jumpdesktop.vbs" /daemon-only`).
Whenever you open Jump Desktop from the original shortcut, Start Menu, or a `jump://` URL, the daemon detects the process and hot-injects `jumpdesktop_zh.dll` automatically.

### 3. CLI Commands

```powershell
# Check daemon and JumpClient.exe injection status
node "$env:USERPROFILE\.jumpdesktop-cn\index.js" --status

# Toggle Chinese / English live (running windows refresh in ~1.5s without restart)
node "$env:USERPROFILE\.jumpdesktop-cn\index.js" --toggle

# Suspended-launch Jump Desktop with localization from CLI
node "$env:USERPROFILE\.jumpdesktop-cn\index.js" --launch
```

### 4. Customizing Translations & Collecting Missing Strings
- **Edit Dictionary**: Edit `%USERPROFILE%\.jumpdesktop-cn\i18n_zh.json` directly—changes hot-reload automatically within ~1.5 seconds without recompiling.
  - `contexts`: Context-scoped translations (e.g., `MainWindow`, `RDWindowQt`, `ServerSettingsWindow`, `QPlatformTheme`).
  - `exact`: Global exact-match translations.
  - `patterns`: Dynamic template rules supporting `{1}`, `{2}`, `{3}` placeholders.
- **Discover Missing Strings**: Set `"logUntranslated": true` in `%USERPROFILE%\.jumpdesktop-cn\config.json`. Any unmatched English UI strings encountered at runtime are deduplicated and written to `%USERPROFILE%\.jumpdesktop-cn\untranslated.log`.

---

## Configuration (`config.json`)

```json
{
  "enabled": true,
  "logUntranslated": false,
  "pollIntervalMs": 1200,
  "jumpClientPath": ""
}
```

| Field | Description | Default |
| --- | --- | --- |
| `enabled` | Enable/disable Chinese localization (supports live hot-toggle) | `true` |
| `logUntranslated` | Log unmatched English UI strings to `untranslated.log` | `false` |
| `pollIntervalMs` | Daemon polling interval (ms) for detecting new `JumpClient.exe` processes | `1200` |
| `jumpClientPath` | Custom path to `JumpClient.exe` (leave empty for auto-detection) | `""` |

---

## Building from Source

Prebuilt `dist/jumpdesktop_zh.dll` and `dist/injector.exe` are included for convenience. To build everything yourself from source:

1. Obtain a 64-bit MinGW-w64 `g++` toolchain (e.g., portable [w64devkit](https://github.com/skeeto/w64devkit/releases)).
2. Windows includes `.NET Framework 4` x64 `csc.exe` out of the box for building `injector.exe`.
3. Run the build script:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
# Or specify g++.exe explicitly:
powershell -ExecutionPolicy Bypass -File .\build.ps1 -GxxPath "C:\path\to\w64devkit\bin\g++.exe"
```

Outputs:
- `dist\jumpdesktop_zh.dll` — Native x64 Qt5 localization engine (statically linked, zero external DLL dependencies)
- `dist\injector.exe` — Lightweight x64 suspended launcher & live injector

---

## Uninstall

```powershell
powershell -ExecutionPolicy Bypass -File "$env:USERPROFILE\.jumpdesktop-cn\uninstall.ps1"
```

Stops the daemon, removes the desktop shortcut, and deletes `%USERPROFILE%\.jumpdesktop-cn`. Official Jump Desktop files remain completely untouched.

---

## Project Structure

```text
jumpdesktop-cn/
├── src/
│   ├── jumpdesktop_zh.cpp     # Native x64 Qt5 IAT hook + live widget sweep + JSON hot-reload engine
│   └── injector.cs            # Lightweight x64 suspended launcher & live DLL injector
├── dist/
│   ├── jumpdesktop_zh.dll     # Compiled localization engine DLL
│   └── injector.exe           # Compiled injector executable
├── index.js                   # Background watcher daemon & CLI
├── i18n_zh.json               # Simplified Chinese dictionary (500+ exact entries + contexts + patterns)
├── config.json                # Default configuration
├── launch-jumpdesktop.vbs     # Silent one-click Windows launcher
├── build.ps1                  # Build script (g++ + Windows csc.exe)
├── install.ps1                # One-click Windows installer
├── uninstall.ps1              # Clean Windows uninstaller
├── README.md                  # Simplified Chinese documentation
├── README.en.md               # English documentation
└── LICENSE                    # MIT License
```

---

## Security & Disclaimer

- **100% Open Source & Offline**: No telemetry, no credential access, no network requests. Everything runs locally inside `%USERPROFILE%\.jumpdesktop-cn`.
- **Antivirus Note**: Because this plugin uses standard Windows DLL injection (`CreateRemoteThread` + `LoadLibraryW`), some heuristic scanners may flag the injector or DLL. You are encouraged to inspect `src/jumpdesktop_zh.cpp` and `src/injector.cs` and compile from source.
- **Affiliation**: This is an independent community localization project and is not affiliated with Phase Five Systems / Jump Desktop.

## License

Licensed under the [MIT License](LICENSE). Issues and Pull Requests for additional translations are welcome!
