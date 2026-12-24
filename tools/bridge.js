// ---- The plugin ----
// Inside the plugin the sound is made in C++, so this part sends it what changed on the page and shows what it sends back.
const IDS = @@IDS@@, STOP = 3, KEYS_ON = 1, NEWS = 2;
const post = m => window.IPlugSendMsg?.(m), valueOf = id => id === "latch" ? latch : state[id];
const share = (id, v) => typeof v === "boolean" ? +v : spot(PARTS[id], v);
// sent is what the plugin knows already. Nothing goes out before the plugin has sent its own settings, or the page's would replace them.
let live = false, sent = {}, sentKeys = 0, gesture = null, midi = new Set(), wheels = {mod: 0, bend: 0};
function sound() {
  if (!live) return;
  IDS.forEach((id, paramIdx) => {
    const v = valueOf(id);
    if (v === sent[id]) return;
    sent[id] = v;
    // A whole drag is one gesture, so that the DAW records and undoes it as one.
    const dragging = held?.id === id;
    if (!dragging || gesture === null) post({msg: "BPCFUI", paramIdx});
    if (dragging) gesture = paramIdx;
    post({msg: "SPVFUI", paramIdx, value: share(id, v)});
    if (!dragging) post({msg: "EPCFUI", paramIdx});
  });
  let bits = 0; for (const n of playing) bits |= 1 << n;
  if (bits !== sentKeys) { sentKeys = bits; post({msg: "SAMFUI", msgTag: KEYS_ON, ctrlTag: -1, data: btoa(String.fromCharCode(bits & 255, bits >> 8 & 255, bits >> 16 & 255))}); }
}
const tell = sound, wake = () => {};
function endGesture() { if (gesture !== null) post({msg: "EPCFUI", paramIdx: gesture}); gesture = null; }
// Every key to show as on: the ones tapped here and the ones that come from the song or a MIDI keyboard.
const lit = () => new Set([...playing, ...midi]);
function showWheels() { for (const id of ["mod", "bend"]) { const p = PARTS[id]; elements[id].style.setProperty("--v", Math.min(1, Math.max(0, spot(p, state[id]) + wheels[id]))); } }

// iPlug2 calls these by name.
window.SPVFD = (index, share) => {
  const id = IDS[index], p = PARTS[id];
  if (!id || held?.id === id) return;
  if (id === "latch") { sent.latch = share >= .5; if (latch !== sent.latch) setLatch(sent.latch); return; }
  const v = typeof p.first === "boolean" ? share >= .5 : +(Math.round(valueAt(p, share) / p.step) * p.step).toFixed(2);
  sent[id] = v;
  if (v === state[id]) return;
  state[id] = v; show(id); kept = null; $("reset").textContent = "Reset";
  if (id === "power" && !v) { playing.clear(); fingers.clear(); sound(); }
  drawKeys(); news(); if (id === "mod" || id === "bend") showWheels();
};
window.SAMFD = (tag, size, data) => {
  if (tag !== KEYS_ON && tag !== NEWS) return;
  const bytes = [...atob(data)].map(c => c.charCodeAt());
  if (tag === KEYS_ON) {
    sentKeys = bytes[0] | bytes[1] << 8 | bytes[2] << 16; live = true;
    // Without latch nothing can still be holding a key down when the window opens.
    playing = new Set(latch ? [...Array(24).keys()].filter(n => sentKeys >> n & 1) : []);
    drawKeys(); news(); return sound();
  }
  const [hot, sounding, lever, wheel, ...notes] = bytes;
  $("overload").classList.toggle("on", !!hot);
  for (const k of keys) k.classList.toggle("hit", sounding > 0 && +k.dataset.key === sounding - 49);
  wheels = {mod: wheel / 127, bend: (lever - 127) / 254}; showWheels();
  const next = new Set(); for (let n = 0; n < 128; n++) if (notes[n >> 3] >> (n & 7) & 1) next.add(n - 48);
  if (next.size !== midi.size || [...next].some(n => !midi.has(n))) { midi = next; drawKeys(); news(); }
};
for (const name of ["SCVFD", "SCMFD", "SMMFD", "SSMFD"]) window[name] = () => {};
// Lets the space bar start and stop the song after a click here, instead of pressing whatever was clicked.
addEventListener("pointerup", () => setTimeout(() => document.activeElement?.blur()));

