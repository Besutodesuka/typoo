<div align="center">

# ⌨️ Typoo

### Typed it in the wrong language again? Don't retype it.

**Fix text typed in the wrong keyboard layout, anywhere on your Mac.**

![macOS 13+](https://img.shields.io/badge/macOS-13%2B-000000?logo=apple&logoColor=white)
![Windows 10+](https://img.shields.io/badge/Windows-10%2B-0078D4?logo=windows&logoColor=white)
![Swift](https://img.shields.io/badge/Swift-one%20file-F05138?logo=swift&logoColor=white)
![Dependencies](https://img.shields.io/badge/dependencies-0-brightgreen)
![Network](https://img.shields.io/badge/network-none-blue)
[![License: MIT](https://img.shields.io/badge/license-MIT-yellow)](LICENSE)

`l;ylfu` &nbsp;→&nbsp; **⌃⌥⌘T** &nbsp;→&nbsp; `สวัสดี`

[Install](#installation) · [Windows](#windows) · [Usage](#usage) · [How it works](#how-it-works) · [Troubleshooting](#troubleshooting)

</div>

---

## 😩 The pain

If you type in more than one language, you know this one.

You're typing fast, eyes on your notes or the other window or the keyboard. You look up at the screen and see:

```
ณ ฟท เนรืเ ะน [k'0kd
```

At some point the input source switched. Maybe you hit the shortcut by accident, maybe the app kept a different
layout than the last window, maybe you forgot you had changed it. Now the whole line is unreadable, and the fix is:

1. Select it and delete it.
2. Switch the layout.
3. Type the whole thing again.
4. Try to remember what you were going to say next.

It happens more times a day than you can count, and each time it costs you the sentence and your train of thought.

## ✨ The fix

Every character you typed still records which key you pressed. Typoo reads those keys back on the layout you
meant to use. Select the text, press **⌃⌥⌘T** (or right-click → **Typoo**), and you get:

```
I am going to บางจาก
```

No deleting, no switching, no retyping.

| You typed (wrong layout) | Typoo gives you |
| ------------------------ | --------------- |
| `l;ylfu`                 | `สวัสดี`         |
| `สวัสดี`                  | `l;ylfu`        |
| `ghbdtn`                 | `привет`        |
| `ณ ฟท เนรืเ ะน [k'0kd`    | `I am going to บางจาก` |

## Features

- **Works with your own keyboard layouts.** Typoo reads the layouts enabled in
  System Settings → Keyboard → Input Sources and builds its key map from them. It has no
  hard-coded tables, so it supports any pair macOS supports: Thai (Kedmanee or Pattachote), Russian, Greek, Hebrew,
  Arabic, Dvorak, and so on. It has been tested with ABC ⇄ Thai so far.
- **Finds the direction for you, even in mixed text.** It splits the selection into chunks by the layout each one
  was typed in, then converts every chunk to the other layout. You can fix a whole sentence that switches languages
  in one go.
- **Works in any app** through a global hotkey, including Chrome, Slack, VS Code, Discord and other Electron apps.
- **Right-click menu** in native apps (TextEdit, Notes, Mail, Safari, Pages, …) through macOS Services.
- **Keeps your clipboard.** The hotkey borrows the clipboard for a moment, then puts back what was there.
- **Small and private.** One Swift file with no dependencies and no network access. No dock icon.
  Your text never leaves your Mac.

## Requirements

- macOS 13 Ventura or later (Apple Silicon or Intel)
- Xcode Command Line Tools, for `swiftc` and `make`. You don't need the full Xcode app.
- At least two keyboard layouts enabled in System Settings → Keyboard → Input Sources

## Installation

Typoo is installed by building it from source. It takes about a minute.

**1. Install the Xcode Command Line Tools** (skip this if `swiftc --version` already works):

```sh
xcode-select --install
```

**2. Clone the repository and install:**

```sh
git clone https://github.com/besutodesuka/typoo.git
cd typoo
make install
```

`make install`:

1. builds `Typoo.app`
2. copies it to `~/Applications`
3. registers the right-click menu item
4. adds a login item so the hotkey works after a restart
5. starts Typoo

You won't see a window or a dock icon, because Typoo runs in the background.

**3. Allow Accessibility access (for the hotkey).** The first time you press **⌃⌥⌘T**, macOS asks
you to allow Typoo in System Settings → Privacy & Security → Accessibility. Turn it on,
then select your text again and press the hotkey.

The right-click menu works without this permission.

## Windows

Typoo for Windows is one small C file, [`typoo.c`](typoo.c), that builds a single `typoo.exe`. It has no installer,
needs no admin rights and needs no runtime. It does the same conversion as the Mac app, using the keyboard layouts you
enabled in Settings → Time & language → Language & region.

**Install:** double-click `typoo.exe`. It copies itself to `%LOCALAPPDATA%\Programs\Typoo`, starts at every
sign-in, and starts now. A message box confirms it is running. The first time you open it, Windows SmartScreen may warn
that the app is unrecognized, because the exe is not code-signed. Click **More info → Run anyway**.

**Use:** select the mistyped text and press **Ctrl+Alt+Win+T**.

**Upgrade:** double-click the new `typoo.exe`. It stops the running copy and replaces it.

**Uninstall:** Settings → Apps → Installed apps → **Typoo** → Uninstall. You can also run
`%LOCALAPPDATA%\Programs\Typoo\typoo.exe --uninstall`.

How the Windows version differs from the Mac app:

- **Hotkey only.** Windows has no right-click menu for selected text that other apps can add to.
- **Always uses the clipboard.** It sends Ctrl+C, converts, sends Ctrl+V and then puts your clipboard back.
  Text, rich text, HTML, images and copied files are restored. Typoo keeps its own clipboard writes out of Win+V
  history, but the mistyped text that Ctrl+C copies does show up there.
- **Two Latin layouts cancel out.** If you also enable a second Latin layout (UK, US-International, Japanese), almost
  every Latin letter can be typed on both, so English → Thai does nothing. Keep only the two layouts you switch between.
- **Terminals are skipped.** In Command Prompt, PowerShell, Windows Terminal and Git Bash, Ctrl+C with nothing selected
  would stop the running program, so the hotkey does nothing there. Terminals inside other apps, such as the VS Code
  terminal, can't be detected. Don't press the hotkey in them with nothing selected.
- **Not in admin windows.** Windows blocks keystrokes from normal apps into apps running as administrator.

**Build:** on a Mac, `brew install mingw-w64` and then `make windows`. On Windows with MSYS2 or w64devkit,
`make windows WINCC=gcc`. Either way you get `build/typoo.exe`.

**Test:** with the US and Thai Kedmanee layouts enabled, run `./test.sh build/typoo.exe` from Git Bash.

## Usage

### Hotkey (any app)

1. Select the mistyped text.
2. Press **⌃⌥⌘T** (Control + Option + Command + T).

### Right-click menu (native apps)

1. Select the mistyped text.
2. Right-click → **Typoo**. If it isn't shown directly, look under **Services**.

macOS always puts Services at the bottom of the menu. If you have many services enabled, Typoo is grouped under
**Services**. To bring it to the top level, turn off the services you don't use in
System Settings → Keyboard → Keyboard Shortcuts → Services.

## How it works

1. Typoo asks macOS for every keyboard layout you have enabled (`TISCreateInputSourceList`). For each
   layout it reads which character every key produces, with and without Shift (`UCKeyTranslate`).
2. Each character that only one layout can produce marks which layout it was typed in. Characters
   that more than one layout can produce, such as spaces and shared punctuation, join the chunk before them.
3. Each character is mapped back to the physical key that produced it. That key is then looked up in
   the other layout.

The **right-click** item is a standard macOS Service, so the app gives the converted text straight back.

The **hotkey** sends ⌘C, converts the copied text, sends ⌘V, and then restores your clipboard. Sending
keystrokes to other apps is why macOS asks for Accessibility permission.

## Configuration

To change the hotkey, edit `hotKey` near the top of the hotkey section in [`Typoo.swift`](Typoo.swift), then
run `make install` again:

```swift
let hotKey = (code: kVK_ANSI_T, mods: controlKey | optionKey | cmdKey) // ⌃⌥⌘T
```

Key codes (`kVK_*`) and modifiers (`cmdKey`, `optionKey`, `controlKey`, `shiftKey`) come from Carbon's `Events.h`.

You can also give the right-click item its own shortcut in System Settings → Keyboard →
Keyboard Shortcuts → Services → Text → Typoo. That shortcut works only in apps that support Services.

## Troubleshooting

**Typoo isn't in the right-click menu.**
- Make sure the selected text is editable. Services that replace text only show up for editable text.
- Turn it on in System Settings → Keyboard → Keyboard Shortcuts → Services → Text → **Typoo**.
- Refresh the Services list, or log out and back in:
  ```sh
  /System/Library/CoreServices/pbs -update
  ```

**The hotkey does nothing.**
- Check that Typoo is running: `pgrep -x Typoo`. If it isn't, start it with `open ~/Applications/Typoo.app`.
- Check that Typoo is allowed in System Settings → Privacy & Security → Accessibility.
- Another app might already use ⌃⌥⌘T. Run `log show --last 5m --predicate 'process == "Typoo"'` and look for
  `hotkey ⌃⌥⌘T unavailable`, then [choose another key](#configuration).

**The hotkey stopped working after I rebuilt Typoo.**
macOS ties Accessibility permission to the exact binary, and every rebuild produces a new one. Remove
Typoo from the Accessibility list with the **–** button, then press the hotkey again to grant permission again.

**The text isn't converted, or comes out wrong.**
- Typoo converts between the layouts that are enabled *now*. Enable the layout you typed in.
- If you have three or more layouts enabled, Typoo converts into the first layout in your list
  other than the one it detected. Disable the layouts you don't need, or reorder them.

## Uninstall

From the cloned repository:

```sh
make uninstall
```

This stops Typoo and removes `~/Applications/Typoo.app` and its login item. You can also remove the
Accessibility entry in System Settings → Privacy & Security → Accessibility.

## Limitations

- The right-click menu shows only in apps that support macOS Services. Use the hotkey everywhere else.
- If you press the hotkey with nothing selected in an app that copies the whole line on ⌘C (VS Code, for example),
  Typoo converts and pastes that line.
- Only the main key block is mapped, with and without Shift. Option-layer characters and dead keys are left unchanged.
- Input methods without a plain keyboard layout (for example, Japanese or Chinese IMEs) are not supported.

## Development

```
Typoo.swift             app: layout mapping, conversion, Service handler, hotkey
typoo.c                 Windows app: the same conversion, hotkey, self-install
Info.plist              app bundle and Services (right-click) declaration
app.typoo.Typoo.plist   LaunchAgent that starts Typoo at login
Makefile                build / test / install / uninstall
test.sh                 conversion tests
```

```sh
make build    # build build/Typoo.app
make test     # build and run the conversion tests
```

You can run the conversion from the command line without the GUI:

```sh
build/Typoo.app/Contents/MacOS/Typoo --convert 'l;ylfu'   # → สวัสดี
```

`test.sh` assumes the **ABC** and **Thai** layouts are enabled. To test other layouts, add `check` lines
for your own pair.

## Contributing

Issues and pull requests are welcome, especially test cases for layout pairs other than ABC ⇄ Thai.
Please run `make test` before you open a PR.

## License

[MIT](LICENSE)
