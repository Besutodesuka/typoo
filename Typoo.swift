// Typoo: select text typed in the wrong keyboard layout, right-click → Typoo, get it re-typed
// in your other enabled layout (e.g. "l;ylfu" ⇄ "สวัสดี" with ABC + Thai).
import Cocoa
import Carbon

/// One enabled keyboard layout, as key positions ⇄ characters.
/// A "key" is keycode * 2 + shift.
struct Layout {
    let name: String
    var keyFor: [Unicode.Scalar: Int] = [:]
    var charFor: [Int: Unicode.Scalar] = [:]
}

/// Reads the layouts enabled in System Settings → Keyboard → Input Sources.
func enabledLayouts() -> [Layout] {
    let filter = [kTISPropertyInputSourceType as String: kTISTypeKeyboardLayout as String] as CFDictionary
    guard let sources = TISCreateInputSourceList(filter, false)?.takeRetainedValue() as? [TISInputSource] else { return [] }
    return sources.compactMap { src in
        guard let dataPtr = TISGetInputSourceProperty(src, kTISPropertyUnicodeKeyLayoutData),
              let namePtr = TISGetInputSourceProperty(src, kTISPropertyLocalizedName) else { return nil }
        let data = Unmanaged<CFData>.fromOpaque(dataPtr).takeUnretainedValue() as Data
        var layout = Layout(name: Unmanaged<CFString>.fromOpaque(namePtr).takeUnretainedValue() as String)
        data.withUnsafeBytes { raw in
            let uchr = raw.bindMemory(to: UCKeyboardLayout.self).baseAddress!
            for shift in 0...1 {
                for code in 0...50 { // main key block only; keypad would duplicate digits
                    var dead: UInt32 = 0, len = 0
                    var buf = [UniChar](repeating: 0, count: 4)
                    let mods = UInt32(shift == 1 ? (shiftKey >> 8) & 0xFF : 0)
                    guard UCKeyTranslate(uchr, UInt16(code), UInt16(kUCKeyActionDown), mods, UInt32(LMGetKbdType()),
                                         OptionBits(kUCKeyTranslateNoDeadKeysMask), &dead, 4, &len, &buf) == noErr,
                          len == 1, let s = Unicode.Scalar(buf[0]) else { continue }
                    let key = code * 2 + shift
                    layout.charFor[key] = s
                    if layout.keyFor[s] == nil { layout.keyFor[s] = key } // unshifted wins
                }
            }
        }
        return layout
    }
}

/// Re-types `text` as if the same keys were pressed on the other layout.
/// Mixed text is handled per chunk: "ณ ฟท [k'0kd'" → "I am บางจาก".
/// Scalars, not Characters: Thai vowels/tone marks fuse into one grapheme cluster.
func convert(_ text: String, layouts: [Layout]) -> String {
    guard layouts.count >= 2 else { return text }
    let scalars = Array(text.unicodeScalars)
    // Owner = the only layout that can type this character; nil when none or several can.
    let owners: [Int?] = scalars.map { s in
        let can = layouts.indices.filter { layouts[$0].keyFor[s] != nil }
        return can.count == 1 ? can[0] : nil
    }
    // Shared characters (space, common punctuation) join the chunk before them; leading ones join the first chunk.
    guard var chunk = owners.compactMap({ $0 }).first else { return text }
    var out = String.UnicodeScalarView()
    for (s, owner) in zip(scalars, owners) {
        chunk = owner ?? chunk
        // shortcut: with 3+ layouts the target is just the first other one; add a picker if anyone needs that.
        let src = layouts[chunk], dst = layouts[chunk == 0 ? 1 : 0]
        out.append(src.keyFor[s].flatMap { dst.charFor[$0] } ?? s)
    }
    return String(out)
}

final class Service: NSObject {
    @objc(convert:userData:error:)
    func convert(_ pboard: NSPasteboard, userData: String?, error: AutoreleasingUnsafeMutablePointer<NSString>) {
        guard let text = pboard.string(forType: .string) else { error.pointee = "Typoo: no text selected"; return }
        pboard.clearContents()
        pboard.setString(Typoo.convert(text, layouts: enabledLayouts()), forType: .string)
    }
}

// Hotkey path: works in any app (Chrome, Electron…) via copy → convert → paste. Needs Accessibility.
let hotKey = (code: kVK_ANSI_T, mods: controlKey | optionKey | cmdKey) // ⌃⌥⌘T

func pressCmd(_ key: Int, _ char: Character) {
    for down in [true, false] {
        let e = CGEvent(keyboardEventSource: nil, virtualKey: CGKeyCode(key), keyDown: down)
        e?.flags = .maskCommand
        // Without this, a Thai (or any non-Latin) active layout makes the event carry "แ" instead of "c",
        // and native apps (which match shortcuts by character, unlike Chromium) ignore the ⌘C.
        e?.keyboardSetUnicodeString(stringLength: 1, unicodeString: [UniChar(char.asciiValue!)])
        e?.post(tap: .cghidEventTap)
    }
}

/// Polls `done` for up to `seconds`; returns whether it became true.
func wait(_ seconds: Double, until done: () -> Bool) -> Bool {
    let end = Date().addingTimeInterval(seconds)
    while !done() {
        if Date() > end { return false }
        usleep(20_000)
    }
    return true
}

typealias SavedClipboard = [[(NSPasteboard.PasteboardType, Data)]]

func restore(_ saved: SavedClipboard) {
    let pb = NSPasteboard.general
    pb.clearContents()
    pb.writeObjects(saved.map { pairs in
        let item = NSPasteboardItem()
        for (type, data) in pairs { item.setData(data, forType: type) }
        return item
    })
}

func fixSelection() {
    let prompt = [kAXTrustedCheckOptionPrompt.takeUnretainedValue() as String: true] as CFDictionary
    guard AXIsProcessTrustedWithOptions(prompt) else { return } // first use: macOS asks to allow Typoo
    // Let the user release ⌃⌥⌘ first, so apps don't read our ⌘C as ⌃⌥⌘C.
    _ = wait(1) {
        CGEventSource.flagsState(.combinedSessionState).isDisjoint(with: [.maskControl, .maskAlternate, .maskCommand, .maskShift])
    }
    let pb = NSPasteboard.general
    // shortcut: saves only data the clipboard holds right now (not lazily promised data); fine for text/images/files.
    let saved: SavedClipboard = (pb.pasteboardItems ?? []).map { item in
        item.types.compactMap { type in item.data(forType: type).map { (type, $0) } }
    }
    let before = pb.changeCount
    pressCmd(kVK_ANSI_C, "c")
    guard wait(0.5, until: { pb.changeCount != before }) else { return } // nothing selected
    guard let text = pb.string(forType: .string) else { restore(saved); return }
    pb.clearContents()
    pb.setString(convert(text, layouts: enabledLayouts()), forType: .string)
    let ours = pb.changeCount
    pressCmd(kVK_ANSI_V, "v")
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) {
        if pb.changeCount == ours { restore(saved) } // skip if user copied something else meanwhile
    }
}

let args = CommandLine.arguments
if let i = args.firstIndex(of: "--convert"), i + 1 < args.count { // CLI for tests: Typoo --convert TEXT
    print(convert(args[i + 1], layouts: enabledLayouts()))
    exit(0)
}

let service = Service()
NSApplication.shared.servicesProvider = service
NSUpdateDynamicServices()

var pressed = EventTypeSpec(eventClass: OSType(kEventClassKeyboard), eventKind: UInt32(kEventHotKeyPressed))
InstallEventHandler(GetApplicationEventTarget(), { _, _, _ in fixSelection(); return noErr }, 1, &pressed, nil, nil)
var hotKeyRef: EventHotKeyRef?
let hotKeyStatus = RegisterEventHotKey(UInt32(hotKey.code), UInt32(hotKey.mods), EventHotKeyID(signature: 0x5459504F, id: 1),
                                       GetApplicationEventTarget(), 0, &hotKeyRef)
if hotKeyStatus != noErr { NSLog("Typoo: hotkey ⌃⌥⌘T unavailable (OSStatus %d)", hotKeyStatus) }

NSApplication.shared.run()
