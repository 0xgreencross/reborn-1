// SPDX-License-Identifier: GPL-3.0-only
// What a tester found, from the feedback page: only with an install link that works.
import { answer, body, addFeedback, mayInstall, store } from "../lib/beta.mjs";

export default async (req, context) => {
  const b = await body(req, 20000), st = store(context);
  if (!(await mayInstall(st, b?.key))) return answer(403, { error: "key" });
  const text = typeof b.text === "string" ? b.text.trim() : "";
  if (!text || text.length > 4000 || !["broken", "idea", "other"].includes(b.about)) return answer(400, { error: "text" });
  const version = typeof b.version === "string" ? b.version.slice(0, 40) : "";
  return (await addFeedback(st, b.key, { about: b.about, text, version })) ? answer(200, { ok: true }) : answer(429, { error: "many" });
};

export const config = {
  path: "/api/feedback",
  method: "POST",
  rateLimit: { action: "rate_limit", aggregateBy: ["ip", "domain"], windowSize: 60, windowLimit: 6 },
};
