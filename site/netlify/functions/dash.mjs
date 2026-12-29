// SPDX-License-Identifier: GPL-3.0-only
// The private dashboard's only door (public/dash), behind the mail page's sign-in, and the owner's (tools/dash.mjs).
import { body, isOwner, store } from "../lib/beta.mjs";
import { isDevice, tokenOf } from "../lib/devices.mjs";
import { numbers, tell } from "../lib/numbers.mjs";

const answer = (status, v) => Response.json(v, { status, headers: { "cache-control": "no-store" } });

export default async (req, context) => {
  const owner = isOwner(req, Netlify.env.get("BETA_OWNER_KEY"));
  if (!owner && req.headers.get("origin") !== new URL(req.url).origin) return answer(403, { error: "origin" });
  const st = store(context);
  if (!owner && !(await isDevice(st, tokenOf(req)))) return answer(403, { error: "device" });
  const b = await body(req, 200000);
  if (b?.do === "read") return answer(200, await numbers(st));
  if (b?.do === "tell" && owner && b.told && typeof b.told === "object" && !Array.isArray(b.told)) { await tell(st, b.told); return answer(200, { ok: true }); }
  return answer(400, { error: "do" });
};

export const config = {
  path: "/api/dash",
  method: "POST",
  rateLimit: { action: "rate_limit", aggregateBy: ["ip", "domain"], windowSize: 60, windowLimit: 30 },
};
