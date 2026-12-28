export const $ = <T extends HTMLElement>(s: string) => document.querySelector<T>(s)!;
export const canSerial = "serial" in navigator;

/** The browser asks before leaving the page while this says there is something to lose. */
export const guard = (risky: () => boolean) => addEventListener("beforeunload", (e) => { if (risky()) e.preventDefault(); });

export const oops = (e: unknown, via?: string) => {
  const m = e instanceof Error ? e : new Error(String(e));
  if (m.name === "NotFoundError") return "No radio picked. Nothing happened.";
  // The browser gives the same error for a radio out of reach and for one that lost its half of the pairing.
  if (via === "ble" && m.name === "NetworkError") return "Bluetooth could not connect. If this computer has paired with the radio before, forget it in the computer's Bluetooth settings and try again. A radio that was wiped or reinstalled needs that. Also close the phone app, since a radio only talks to one at a time.";
  if (m.name === "InvalidStateError" || m.name === "NetworkError") return "That port is busy. Close other apps or tabs that are using the radio, unplug it, plug it back in and try again.";
  return m.message;
};
