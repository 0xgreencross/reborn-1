// SPDX-License-Identifier: GPL-3.0-only
import { SYSTEMS, address, answer, body, signUp, store } from "../lib/beta.mjs";

export default async (req, context) => {
  const b = await body(req);
  if (b?.company) return answer(200, { ok: true });                   // the field people don't see: a robot filled it in
  const email = address(b?.email);
  if (!email || !SYSTEMS.includes(b.os)) return answer(400, { error: "email" });
  await signUp(store(context), email, b.os);
  return answer(200, { ok: true });                                   // the same answer for an address that's already there
};

export const config = {
  path: "/api/signup",
  method: "POST",
  rateLimit: { action: "rate_limit", aggregateBy: ["ip", "domain"], windowSize: 60, windowLimit: 6 },
};
