#!/usr/bin/env python3
"""Makes the plugin's page from the website's: python3 tools/make-page.py path/to/zebrarp/index.html

The website stays the original. Every change below must match its text exactly once, so that when the website changes
in a way that matters here, this stops with an error instead of making a broken page."""
import os, re, sys

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
page = open(sys.argv[1], encoding="utf-8").read()
read = lambda p: open(os.path.join(root, p), encoding="utf-8").read()
ids = re.findall(r"\w+", re.search(r"kIds\[kCount\] = \{(.*?)\};", read("src/Settings.h"), re.S)[1])

def swap(old, new):
    global page
    if page.count(old) != 1: sys.exit(f"Found {page.count(old)} times, not once: {old[:90]}")
    page = page.replace(old, new)
def cut(start, end, new=""):
    a = page.index(start); swap(page[a:page.index(end, a)], new)

# The sound engine is in C++, and there is no browser tab, phone or search engine to describe the page to.
cut("<script>\n// The sound. Nothing here touches the page", "<script>\n{\nconst $ =")
for start in ['<meta name="claude:search"', '<meta name="description"', '<link rel="icon"', '<link rel="apple-touch-icon"', '<meta name="apple-mobile-web-app-capable"', '<meta name="apple-mobile-web-app-title"']: cut(start, "\n", "")
cut("// ---- Sound ----", "// ---- Playing ----", read("tools/bridge.js").replace("@@IDS@@", "[" + ", ".join(f'"{i}"' for i in ids) + "]"))
# The DAW keeps the settings with the song.
cut("function save()", "\n", "function save() {}")
swap('  try { localStorage.setItem(KEY + "-latch", on ? "on" : "off"); } catch {}\n', "")
cut("const hot = window.claude?.hot;", "}\n</script>", 'Object.keys(PARTS).forEach(show); drawKeys(); news();\ntry { open = localStorage.getItem(KEY + "-tab") || open; } catch {}\narrange();\n')
# Tapping a key can't be the first tap that wakes the sound up.
swap("  due = true; drawKeys(); news(); tell(); wake();", "  drawKeys(); news(); tell();")
cut("  // The very first tap also has to start the sound engine", "\n}\n", "  end();")
swap("held = null; el.classList.remove(\"held\");", "held = null; el.classList.remove(\"held\"); endGesture();")
# The page fills the window exactly, so that it never scrolls by a few pixels.
swap("min-height:calc(100% - 66px)", "min-height:calc(100% - 70px)")
# Stop also ends notes that the song or a MIDI keyboard holds.
swap("function stopAll() { playing.clear();", 'function stopAll() { post({msg: "SAMFUI", msgTag: STOP, ctrlTag: -1, data: ""}); playing.clear(); sentKeys = 0;')
# Notes that come from outside light their keys too, and can lie beyond the 24 on screen.
swap("const noteName = n => NOTES[n % 12] + (3 + state.octave + (n / 12 | 0));", "const noteName = n => NOTES[(n % 12 + 12) % 12] + (3 + state.octave + Math.floor(n / 12));")
swap("const list = [...playing].sort", "const list = [...lit()].sort")
swap('setAttribute("aria-pressed", playing.has(+k.dataset.key));\n  $("stop").disabled = !playing.size;', 'setAttribute("aria-pressed", lit().has(+k.dataset.key));\n  $("stop").disabled = !lit().size;')
# The arpeggiator can follow the song.
swap('name: "Arpeggiator", tab: "Arp", n: 2, wide: 5', 'name: "Arpeggiator", tab: "Arp", n: 3, wide: 7')
swap('arp: flip("Arpeggiator", [1, 1, 2, 2], false', 'arp: flip("Arpeggiator", [1, 1, 2], false')
swap('    arpRate: knob("Tempo", [3, 1, 2]', '''    arpSync: flip("Follow the song", [1, 2, 2], true, {label: "Sync to song", tip: "On: steps keep to the song's tempo and beats. Off: they go by the tempo knob"}),
    arpStep: knob("Step", [1, 3, 2], 2, {max: 6, step: 1, pick: true, marks: ["2", "4", "8", "8T", "16", "16T", "32"].map((d, i) => [i, d]), say: v => ["1/2 note", "1/4 note", "1/8 note", "1/8 triplet", "1/16 note", "1/16 triplet", "1/32 note"][v]}),
    arpRate: knob("Tempo", [3, 1, 2]''')
swap('arpOctaves: knob("Octaves", [5, 1, 2]', 'arpOctaves: knob("Octaves", [3, 3, 2]')
swap('arpGate: knob("Gate", [5, 2, 2]', 'arpGate: knob("Gate", [5, 1, 2]')
swap("arpRate: [2, 2, 4], arpShape: [2, 3, 4], arpOctaves: [2, 4, 4], arpGate: [2, 5, 4]", "arpSync: [2, 2, 4], arpStep: [2, 3, 4], arpRate: [2, 4, 4], arpShape: [2, 5, 4], arpOctaves: [2, 6, 4], arpGate: [2, 7, 4]")
swap('  if (p.kind === "switch") return e.setAttribute("aria-checked", v);', '''  if (id === "arpSync") { elements.arpRate.classList.toggle("dim", v); elements.arpStep.classList.toggle("dim", !v); }
  if (p.kind === "switch") return e.setAttribute("aria-checked", v);''')
swap("state.arp && state.arpRate <= 300", "state.arp && (state.arpSync ? state.arpStep < 4 : state.arpRate <= 300)")
swap('if (["power", "arp", "arpRate"].includes(id)) drawKeys();', 'if (["power", "arp", "arpRate", "arpSync", "arpStep"].includes(id)) drawKeys();')

for left in ["localStorage.setItem(KEY,", "AudioContext", "context", "sleepTimer", "due "]:
    if left in page: sys.exit(f"Left over from the website: {left}")
out = os.path.join(root, "resources/web/index.html")
open(out, "w", encoding="utf-8").write(page); print(f"{out}: {len(page)} characters")
