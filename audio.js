// SPDX-License-Identifier: GPL-3.0-only
// The page's sound. wanted() says whether it should be running: a call, another app or a locked screen can stop it on a phone.
export function openAudio(wanted, latencyHint = "interactive") {
  if (navigator.audioSession) navigator.audioSession.type = "playback";       // iPhone: heard with the silent switch on
  const ac = new AudioContext({ sampleRate: 44100, latencyHint });
  const again = () => { if (!document.hidden && ac.state !== "running" && ac.state !== "closed" && wanted()) ac.resume().catch(() => {}); };
  ac.addEventListener("statechange", again);
  document.addEventListener("visibilitychange", again);
  document.addEventListener("pointerdown", again, true);                       // where only a touch may start it again
  return ac;
}
