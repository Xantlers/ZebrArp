// Compares the C++ engine with the one on the website, sample by sample. Usage: node parity.cjs <web index.html> <parity binary>
const fs = require("fs"), {spawnSync} = require("child_process"), [, , page, binary] = process.argv;
const html = fs.readFileSync(page, "utf8"), settings = fs.readFileSync(__dirname + "/../src/Settings.h", "utf8");
Math.random = () => .5;
const makeSynth = eval(html.match(/const makeSynth = ([\s\S]*?\n});?\n<\/script>/)[1].replace(/;$/, ""));
// The page's own controls and panel(), without the page: only the parts that don't draw.
const cut = (a, b) => html.slice(html.indexOf(a), html.indexOf(b, html.indexOf(a)));
const web = new Function("$", "document", cut("const num = v", "for (const id in ROOMY)") + "let state;" + cut("function panel()", "const tell =") + `;return {PARTS, of: s => { state = s; return panel(); }}`)();
const ids = settings.match(/kIds\[kCount\] = \{([\s\S]*?)\};/)[1].match(/\w+/g), first = {...Object.fromEntries(Object.entries(web.PARTS).map(([k, p]) => [k, p.first])), arpSync: false, arpStep: 2, latch: true};
for (const id of ids) if (!(id in first)) throw id; for (const id in first) if (!ids.includes(id)) throw id;
const RATE = 48000, S = RATE, scenes = {
  "first settings": [[{}, "on 0", S], ["on 7", "on 16", S], ["off 0", S]],
  "every wave": [0, 1, 2, 3, 4, 5].map(w => [{wave1: w, wave2: w, wave3: w, range2: 3}, "on 9", S / 4]),
  "mod, resonance, filter": [[{mod: 6, oscMod: true, filterMod: true, emphasis: 9, contour: 8, lfo: 5, toneAttack: 3}, "on 5", S], [{mix: 3, toneMod: true}, S / 2], [{third: false, range3: 0, mix: 0, toneMod: false}, S / 2]],
  "glide and bend": [[{glideOn: true, glide: 6}, "on 2", S / 2], ["on 20", S / 2], [{bend: 2, tune: 1.3}, S / 2]],
  "octave shift": [[{}, "on 4", S / 2], [{octave: 2}, S / 2], [{octave: -2}, S / 2]],
  "chorus, noise off, overdrive": [[{chorus: true, chorusDepth: 9, chorusRate: 7, chorusWidth: 8, vol1: 10, onExt: true, volExt: 9}, "on 0", "on 3", S], [{a440: true}, S / 4], [{jack: true, phones: 3}, S / 4]],
  "arp up": [[{arp: true, arpRate: 260, arpOctaves: 3}, "on 0", "on 4", "on 7", 2 * S], [{arpShape: 1}, S]],
  "arp both ways, fast": [[{arp: true, arpRate: 900, arpOctaves: 6, arpShape: 2, decayOn: false}, "on 1", "on 8", 2 * S], [{arpGate: 10}, S / 2]],
  "arp random and as tapped": [[{arp: true, arpRate: 400, arpShape: 3, arpOctaves: 2}, "on 12", "on 3", "on 9", S], [{arpShape: 4}, S], ["off 12", "off 3", "off 9", S / 2]],
  "all 24 keys": [[{}, ...Array.from({length: 24}, (_, i) => "on " + i), S / 2]],
};
let bad = 0;
for (const [name, steps] of Object.entries(scenes)) {
  const synth = makeSynth(RATE), want = []; let state = {...first}, notes = [], script = RATE + "\n", loud = 0;
  const tell = () => synth.tell({panel: web.of(state), notes: [...notes]});
  for (const step of steps) for (const s of step) {
    if (typeof s === "object") { Object.assign(state, s); script += "panel " + ids.map(id => +state[id]).join(" ") + "\n"; tell(); }
    else if (typeof s === "string") { const [op, n] = s.split(" "); notes = op === "on" ? [...notes, +n] : notes.filter(x => x !== +n); script += `${op} ${+n + 48}\n`; tell(); }
    else { script += `run ${s}\n`; for (let i = 0; i < s; i += 4) { const l = new Float64Array(4), r = new Float64Array(4); synth.render(l, r); for (let k = 0; k < 4; k++) want.push(l[k], r[k]); } }
  }
  const out = spawnSync(binary, {input: script, maxBuffer: 1e9}).stdout, got = new Float64Array(out.buffer.slice(out.byteOffset, out.byteOffset + out.length));
  let worst = 0; for (let i = 0; i < want.length; i++) { worst = Math.max(worst, Math.abs(want[i] - got[i]) || (got[i] === got[i] ? 0 : 9)); loud = Math.max(loud, Math.abs(want[i])); }
  const ok = got.length === want.length && worst < 1e-4 && loud > .01; bad += !ok;
  console.log(`${ok ? "pass" : "FAIL"}  ${name}: peak ${loud.toFixed(2)}, biggest difference ${worst.toExponential(1)}`);
}
process.exit(bad ? 1 : 0);
