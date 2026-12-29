// SPDX-License-Identifier: GPL-3.0-only
// "Delete my email" on the install page: whoever has the link takes the address off the list.
import { answer, body, forgetMe, nextIn, store } from "../lib/beta.mjs";

export default async (req, context) => {
  const b = await body(req), st = store(context);
  if (!(await forgetMe(st, b?.key))) return answer(403, { error: "key" });
  await nextIn(st);
  return answer(200, { ok: true });
};

export const config = {
  path: "/api/forget",
  method: "POST",
  rateLimit: { action: "rate_limit", aggregateBy: ["ip", "domain"], windowSize: 60, windowLimit: 6 },
};
