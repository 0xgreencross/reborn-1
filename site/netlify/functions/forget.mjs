// SPDX-License-Identifier: GPL-3.0-only
// "Delete my email" on the install page: whoever has the link takes the address off the list.
import { answer, body, forgetMe, store } from "../lib/beta.mjs";

export default async (req, context) => {
  const b = await body(req);
  return (await forgetMe(store(context), b?.key)) ? answer(200, { ok: true }) : answer(403, { error: "key" });
};

export const config = {
  path: "/api/forget",
  method: "POST",
  rateLimit: { action: "rate_limit", aggregateBy: ["ip", "domain"], windowSize: 60, windowLimit: 6 },
};
