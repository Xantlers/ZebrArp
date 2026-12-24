// Runs the real plugin inside a pretend DAW and its page in a browser, joined as they are in a DAW.
// Usage: node tests/page.cjs <host binary> [folder for screenshots]
const {chromium} = require("playwright"), {spawn} = require("child_process"), fs = require("fs"), path = require("path");
const [, , binary, shots] = process.argv, page = path.join(__dirname, "../resources/web/index.html");
let bad = 0; const check = (ok, what) => { console.log(`${ok ? "pass" : "FAIL"}  ${what}`); bad += !ok; };
(async () => {
  const host = spawn(binary), waiting = []; let lines = [], rest = "";
  host.stdout.on("data", d => { const all = (rest + d).split("\n"); rest = all.pop(); for (const l of all) if (l === "done") { waiting.shift()(lines); lines = []; } else lines.push(l); });
  host.on("exit", c => { if (c) { console.log("the host crashed", c); process.exit(1); } });
  const tell = cmd => new Promise(r => { waiting.push(r); host.stdin.write(cmd + "\n"); });
  const browser = await chromium.launch(), tab = await browser.newPage({viewport: {width: 1200, height: 790}, deviceScaleFactor: 1}), errors = [], log = [];
  tab.on("pageerror", e => errors.push(e.message)); tab.on("console", m => m.type() === "error" && errors.push(m.text()));
  // Everything runs in order: what the page says goes to the plugin, and what the plugin says goes to the page.
  let queue = Promise.resolve();
  const say = cmd => queue = queue.then(async () => { const out = await tell(cmd); log.push(...out.filter(l => !l.startsWith("js"))); for (const l of out) if (l.startsWith("js ")) await tab.evaluate(l.slice(3)); return out; });
  await tab.exposeFunction("toHost", m => { say("ui " + m); });
  await tab.addInitScript(() => { window.IPlugSendMsg = m => window.toHost(JSON.stringify(m)); });
  const settle = async () => { await tab.waitForTimeout(80); await queue; await tab.waitForTimeout(30); };
  const run = async (n, more = "") => +(await say(`run ${n} ${more}`)).find(l => l.startsWith("peak")).slice(5);
  const open = async () => { await tab.goto("file://" + page); return say("load"); };
  const at = id => tab.locator(`[data-id="${id}"]`), value = id => at(id).getAttribute("aria-valuenow").then(Number), lit = () => tab.locator('[data-key][aria-pressed=true]').evaluateAll(l => l.map(e => +e.dataset.key));
  const snap = async name => { if (shots) await tab.screenshot({path: `${shots}/${name}.png`}); };

  const first = await open(); await settle();
  check(!log.some(l => /^(begin|set)/.test(l)), "opening the window changes no settings");
  // The same ranges and first settings on both sides.
  const list = JSON.parse(Buffer.from(first.find(l => l.startsWith("js SAMFD(-1")).match(/'(.*)'/)[1], "base64")).params;
  const ids = fs.readFileSync(page, "utf8").match(/const IDS = (\[.*?\])/)[1], names = JSON.parse(ids), html = fs.readFileSync(page, "utf8");
  const PARTS = await tab.evaluate(ids => ids.map(id => { const e = document.querySelector(`[data-id="${id}"]`); return e && [e.getAttribute("aria-valuemin"), e.getAttribute("aria-valuemax"), e.getAttribute("aria-valuenow") ?? e.getAttribute("aria-checked") ?? e.getAttribute("aria-pressed")]; }), names);
  const wrong = names.filter((id, i) => { const p = list[i], w = PARTS[i]; if (!w) return !["latch", "octave"].includes(id); if (w[0] === null) return id !== "octave" && p.default !== +(w[2] === "true"); return +w[0] !== p.min || +w[1] !== p.max || Math.abs(+w[2] - p.default) > 1e-6; });
  check(list.length === names.length && !wrong.length, `all ${names.length} settings agree between the page and the plugin ${wrong}`);
  await snap("panel");

  await tab.locator('[data-key="0"]').click(); await settle();
  check(await run(40) > .05 && (await lit()).join() === "0", "a tapped key sounds and stays lit");
  await tab.locator('[data-key="7"]').click(); await settle(); await run(20); await snap("playing");
  await open(); await settle(); check((await lit()).join() === "0,7", "the keys are still on after closing and opening the window");
  await tab.locator('[data-key="0"]').click(); await tab.locator('[data-key="7"]').click(); await settle(); await run(900); check(await run(10) < .001 && !(await lit()).length, "tapping again stops them");

  await say("midi 144 52 90"); await run(20); check((await lit()).join() === "4" && await run(5) > .05, "a MIDI note sounds and lights its key");
  await say("midi 144 84 90"); await run(20); check((await tab.locator("#news").textContent()).includes("C6"), "a MIDI note beyond the keyboard is named");
  await say("midi 128 52 0"); await say("midi 128 84 0"); await run(900); check(await run(5) < .001 && !(await lit()).length, "MIDI notes end");
  await say("midi 144 52 90"); await run(5); await tab.locator("#stop").click(); await settle(); await run(900); check(await run(5) < .001, "Stop all ends a MIDI note too");

  log.length = 0; const box = await at("cutoff").boundingBox(); await tab.mouse.move(box.x + box.width / 2, box.y + box.height / 2); await tab.mouse.down(); for (let i = 1; i < 12; i++) await tab.mouse.move(box.x + box.width / 2, box.y + box.height / 2 - i * 6); await tab.mouse.up(); await settle();
  const cutoff = await value("cutoff"); check(cutoff > 1 && log.filter(l => l === "begin 30").length === 1 && log.filter(l => l === "end 30").length === 1 && log.at(-1) === "end 30" && Math.abs(+log.filter(l => l.startsWith("set 30")).at(-1).split(" ")[2] * 10 - 5 - cutoff) < .001, "dragging a knob is one gesture for the DAW");
  await say("auto 30 0.25"); await run(10); check(await value("cutoff") === -2.5, "automation moves the knob");
  log.length = 0; await say("auto 40 0.5"); await run(10); check(await value("arpRate") === 134 && !log.some(l => l.startsWith("set")), "automation isn't echoed back");
  const wheel = await at("bend").boundingBox(); log.length = 0; await tab.mouse.move(wheel.x + 20, wheel.y + 60); await tab.mouse.down(); await tab.mouse.move(wheel.x + 20, wheel.y + 30, {steps: 4}); await tab.mouse.up(); await settle();
  const b = log.filter(l => /(begin|end|set) 60/.test(l)); let depth = 0, ok = b.length > 4; for (const l of b) { depth += l.startsWith("begin") - l.startsWith("end"); ok &&= depth === 0 || depth === 1; } check(ok && !depth && b.filter(l => l.startsWith("set")).at(-1) === "set 60 0.500000", "the pitch wheel springs back");
  await say("midi 176 1 127"); await say("midi 224 0 127"); await run(10); check(+(await at("mod").evaluate(e => e.style.getPropertyValue("--v"))) === 1 && +(await at("bend").evaluate(e => e.style.getPropertyValue("--v"))) > .95, "a keyboard's wheels move the ones on screen"); await say("midi 176 1 0"); await say("midi 224 0 64");

  await tab.locator('#tabs [data-to="arpeggiator"]').click(); await at("arp").click(); await tab.locator('[data-key="0"]').click(); await tab.locator('[data-key="4"]').click(); await tab.locator('[data-key="7"]').click(); await settle();
  const hits = new Set(); for (let i = 0; i < 30; i++) { await run(5, "1 120"); for (const k of await tab.locator(".hit").evaluateAll(l => l.map(e => +e.dataset.key))) hits.add(k); } check([...hits].sort().join() === "0,4,7", "the arpeggio lights each key in turn");
  await snap("arp"); check(await at("arpRate").evaluate(e => e.classList.contains("dim")) && !(await at("arpStep").evaluate(e => e.classList.contains("dim"))), "with sync on, the tempo knob is dimmed");
  await at("arpSync").click(); await settle(); check(await at("arpStep").evaluate(e => e.classList.contains("dim")), "with sync off, the step knob is");

  await say("save"); await say("restore"); await open(); await settle(); check(await value("cutoff") === -2.5 && await at("arp").getAttribute("aria-checked") === "true" && await at("arpSync").getAttribute("aria-checked") === "false" && !(await lit()).length, "settings come back with the song, and no notes start by themselves");
  log.length = 0; await tab.locator("#reset").click(); await settle(); check(await value("cutoff") === -.6 && log.some(l => l.startsWith("set 39 0")), "Reset reaches the plugin");
  await tab.locator("#reset").click(); await settle(); check(await value("cutoff") === -2.5, "and can be undone");
  await tab.locator("#latch").click(); const key = await tab.locator('[data-key="9"]').boundingBox(); await tab.mouse.move(key.x + 20, key.y + key.height - 20); await tab.mouse.down(); await settle(); await run(20); const held = await lit(); await tab.mouse.up(); await settle(); check(held.join() === "9" && !(await lit()).length, "without latch a key plays while it is held");
  for (const [w, h] of [[380, 700], [800, 760], [1000, 700], [1200, 790], [1440, 860], [1200, 640]]) { await tab.setViewportSize({width: w, height: h}); await tab.waitForTimeout(60); const over = await tab.evaluate(() => [document.documentElement.scrollWidth - innerWidth, document.documentElement.scrollHeight - innerHeight]); check(over[0] <= 0, `fits at ${w}x${h} (page is ${Math.max(0, over[1])} px taller than the window)`); await snap(`size-${w}x${h}`); }
  check(!errors.length, "no errors on the page " + errors.join(" | "));
  await browser.close(); host.stdin.end(); process.exit(bad ? 1 : 0);
})();
