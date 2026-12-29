// SPDX-License-Identifier: GPL-3.0-only
// No news any more, or again: from the page, or from the button in a mail program, which has the key in the address.
import { answer, body, store } from "../lib/beta.mjs";
import { unsubscribe } from "../lib/news.mjs";

export default async (req, context) => {
  const b = await body(req);
  const ok = await unsubscribe(store(context), b?.key ?? new URL(req.url).searchParams.get("key"), b?.back === true);
  return ok ? answer(200, { ok: true }) : answer(403, { error: "key" });
};

export const config = {
  path: "/api/unsubscribe",
  method: "POST",
  rateLimit: { action: "rate_limit", aggregateBy: ["ip", "domain"], windowSize: 60, windowLimit: 30 },
};
