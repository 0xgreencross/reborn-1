// SPDX-License-Identifier: GPL-3.0-only
// The answer has the install link, the same for an address that's already there. Once every place is taken, new addresses go on
// the waiting list, and the answer has a key to take them off it again.
import { SYSTEMS, address, answer, body, invite, leaveKey, nextIn, signUp, store, tell } from "../lib/beta.mjs";

export default async (req, context) => {
  const b = await body(req);
  if (b?.company) return answer(200, { ok: true });                   // the field people don't see: a robot filled it in
  const email = address(b?.email);
  if (!email || !SYSTEMS.includes(b.os)) return answer(400, { error: "email" });
  const st = store(context);
  if (await signUp(st, email, b.os)) {
    const key = await invite(st, email);
    return answer(200, { link: `/install/#${key}`, mailed: await tell(st, email, "joined", key) });
  }
  const key = await leaveKey(st, email), mailed = await tell(st, email, "waiting", key);
  await nextIn(st);
  return answer(200, { waiting: key, mailed });
};

export const config = {
  path: "/api/signup",
  method: "POST",
  rateLimit: { action: "rate_limit", aggregateBy: ["ip", "domain"], windowSize: 60, windowLimit: 6 },
};
