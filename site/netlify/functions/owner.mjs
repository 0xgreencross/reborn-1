// SPDX-License-Identifier: GPL-3.0-only
// For whoever runs the beta (tools/beta.mjs): the list, the feedback, a link for someone, taking it back, forgetting someone.
import { PAGES, address, answer, body, feedback, invite, isOwner, letIn, nextIn, people, revoke, store, waiting } from "../lib/beta.mjs";

export default async (req, context) => {
  if (!isOwner(req, Netlify.env.get("BETA_OWNER_KEY"))) return answer(403, { error: "owner" });
  const b = await body(req), st = store(context);
  if (b?.do === "list") return answer(200, { people: await people(st), waiting: await waiting(st) });
  if (b?.do === "feedback") return answer(200, { feedback: await feedback(st) });
  if (b?.do === "drop" && typeof b.id === "string") { await st.delete(`feedback/${b.id}`); return answer(200, { ok: true }); }
  const email = address(b?.email);
  if (!email) return answer(400, { error: "email" });
  if (b.do === "invite") {
    await letIn(st, email);
    const key = await invite(st, email, true);
    return key ? answer(200, { link: `${/netlify\.app$/.test(new URL(req.url).hostname) ? PAGES : new URL(req.url).origin}/install/#${key}` }) : answer(404, { error: "not signed up" });
  }
  if (b.do === "revoke" || b.do === "forget") {
    if (!(await revoke(st, email, b.do === "forget"))) return answer(404, { error: "not signed up" });
    await nextIn(st);
    return answer(200, { ok: true });
  }
  return answer(400, { error: "do" });
};

export const config = {
  path: "/api/owner",
  method: "POST",
  rateLimit: { action: "rate_limit", aggregateBy: ["ip", "domain"], windowSize: 60, windowLimit: 60 },
};
