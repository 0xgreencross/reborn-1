// SPDX-License-Identifier: GPL-3.0-only
// The sound check: which way the sound goes out (steady or quick), and ten seconds of measuring it, to send as a picture. Nothing leaves the page.
export const VERSION = "30 December 2026, sound 2";       // change it with every change to the sound
const WAYS = [["steady", "Steady"], ["quick", "Quick"]];
export const way = () => { try { const w = localStorage.getItem("reborn-sound"); if (w === "steady" || w === "quick") return w; } catch { } return /Android/.test(navigator.userAgent) ? "steady" : "quick"; };
const choose = (w) => { try { localStorage.setItem("reborn-sound", w); } catch { } };
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
const ms = (s) => `${Math.round(s * 1000)} ms`;

// a dialog with a name and Done
export function sheet(id, name) {
  const d = el("dialog", "sheet hears"), head = el("div", "lead2"), done = el("button", "key", "Done");
  d.id = id; d.setAttribute("aria-label", name);
  head.append(el("h3", "", name), done);
  done.addEventListener("click", () => d.close());
  d.addEventListener("click", (e) => { if (e.target === d) d.close(); });
  d.append(head);
  document.body.append(d);
  return d;
}

async function device() {
  const ua = navigator.userAgent, h = await navigator.userAgentData?.getHighEntropyValues?.(["model", "platformVersion", "fullVersionList"]).catch(() => null);
  const b = h?.fullVersionList?.find((x) => !/Not|Chromium/.test(x.brand));
  if (h) return [h.model, `${h.platform} ${h.platformVersion}`, b ? `${b.brand} ${b.version}` : ""].filter(Boolean).join(", ");
  return ua.replace(/^Mozilla\/5.0 /, "");
}

// ed: play(on), playing(), restart() opens the sound again the chosen way, get sound() { ac, node, busy: ms spent on making sound }
export function soundCheck(button, ed) {
  const d = sheet("hears", "Sound check"), ways = el("div", "ways"), go = el("button", "go", "Test the sound for 10 seconds"), out = el("output"), rows = [];
  ways.setAttribute("role", "group"); ways.setAttribute("aria-label", "How the sound goes out");
  const press = () => [...ways.children].forEach((b, i) => b.setAttribute("aria-pressed", WAYS[i][0] === way()));
  for (const [w, name] of WAYS) { const b = el("button", "key", name); b.addEventListener("click", () => { choose(w); press(); ed.restart(); }); ways.append(b); }
  const show = async (now) => {
    const { ac, node } = ed.sound, lines = [`Version: ${VERSION}`, `Opened ${matchMedia("(display-mode: standalone)").matches ? "as an app" : "in the browser"}`, await device()];
    if (ac) lines.push(`${ac.sampleRate} Hz, output ${ms(ac.baseLatency || 0)} + ${ms(ac.outputLatency || 0)}, ${node?.want ? `reserve ${ms(node.want / ac.sampleRate)}` : "no reserve"}`);
    out.replaceChildren(...[...lines, ...rows, ...(now ? [now] : [])].map((t) => el("p", "", t)));
  };
  go.addEventListener("click", async () => {
    go.disabled = true; [...ways.children].forEach((b) => { b.disabled = true; });
    const mine = !ed.playing();
    if (mine) ed.play(true);
    await show("Listen. Testing now.");
    await new Promise((r) => setTimeout(r, 1000));                                       // the start isn't counted
    const at = () => { const { ac, node, busy } = ed.sound, s = ac.playbackStats ?? ac.playoutStats; return { t: performance.now(), sound: ac.currentTime, busy, holes: node?.holes ?? 0, bad: s?.underrunEvents, lost: s?.underrunDuration }; };
    let on = true, last = performance.now(), pause = 0;
    const look = (now) => { pause = Math.max(pause, now - last); last = now; if (on) requestAnimationFrame(look); };
    const a = at();
    requestAnimationFrame(look);
    await new Promise((r) => setTimeout(r, 10000));
    on = false;
    const b = at(), wall = b.t - a.t, w = WAYS.find((x) => x[0] === way())[1];
    rows.push(`${w}: ran dry ${b.holes - a.holes} times, output faults ${b.bad === undefined ? "not known" : `${b.bad - a.bad} (${ms(b.lost - a.lost)})`}, ${((b.sound - a.sound) * 1000 / wall * 100).toFixed(1)} % of the time played, page busy ${((b.busy - a.busy) / wall * 100).toFixed(0)} %, longest pause ${Math.round(pause)} ms`);
    if (rows.length > 4) rows.shift();
    if (mine && ed.playing()) ed.play(false);
    go.disabled = false; [...ways.children].forEach((x) => { x.disabled = false; });
    await show();
  });
  d.append(el("p", "", "Is the sound choppy? Test it both ways, then send us a picture of this page. Steady is the safer one. With Quick, a key is heard sooner."), ways, go, out);
  press();
  button.setAttribute("aria-haspopup", "dialog");
  button.addEventListener("click", () => { show(); d.showModal(); });
}
