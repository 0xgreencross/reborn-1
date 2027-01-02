// SPDX-License-Identifier: GPL-3.0-only
// What this browser says about itself, for the form's questions. It's filled in where people see it and can change it; nothing is sent from here.
export async function device() {
  const ua = navigator.userAgent, d = navigator.userAgentData, touch = navigator.maxTouchPoints > 1;
  const system = /iPhone|iPod/.test(ua) ? "iPhone" : /iPad/.test(ua) || (/Macintosh/.test(ua) && touch) ? "iPad" : /Android/.test(ua) ? "Android" : /CrOS/.test(ua) ? "Chromebook"
    : /Windows/.test(ua) ? "Windows" : /Macintosh/.test(ua) ? "Mac" : /Linux/.test(ua) ? "Linux" : "";
  let model = "";
  try {                                                          // Chrome and Edge know more than they write in their name
    const v = await d.getHighEntropyValues(["model", "platformVersion"]), n = parseInt(v.platformVersion, 10);
    const version = system === "Windows" ? (n >= 13 ? "11" : n > 0 ? "10" : "") : v.platformVersion?.replace(/(\.0)+$/, "");
    model = [v.model, version && `${{ Mac: "macOS", Chromebook: "ChromeOS" }[system] ?? system} ${version}`].filter(Boolean).join(", ");
  } catch {
    const m = /(?:iPhone )?OS (\d+)[_.](\d+)/.exec(ua), a = /Android (\d+)/.exec(ua);
    if (system === "iPhone" && m) model = `iOS ${m[1]}.${m[2]}`; else if (a) model = `Android ${a[1]}`;     // a Mac always says 10.15 and an iPad says it's a Mac: better nothing
  }
  const at = [["Edge", /Edg(?:A|iOS)?\/(\d+)/], ["Opera", /OPR\/(\d+)/], ["Samsung Internet", /SamsungBrowser\/(\d+)/], ["Firefox", /(?:Firefox|FxiOS)\/(\d+)/], ["Bluefy", /Bluefy\/?(\d*)/],
    ["Chrome", /(?:Chrome|CriOS)\/(\d+)/], ["Safari", /Version\/(\d+(?:\.\d+)?).*Safari/]].map(([n, r]) => [n, r.exec(ua)]).find(([, m]) => m);
  return { system, model, browser: at ? `${at[0]} ${at[1][1]}`.trim() : "" };
}
