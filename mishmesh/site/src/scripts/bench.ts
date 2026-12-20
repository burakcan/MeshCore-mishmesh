export const $ = <T extends HTMLElement>(s: string) => document.querySelector<T>(s)!;
export const canSerial = "serial" in navigator;

/** What the flasher and the configurator have to know about each other: only one can hold the port. */
export const bench = { busy: false, release: async () => {} };

export const oops = (e: unknown) => {
  const m = e instanceof Error ? e : new Error(String(e));
  if (m.name === "NotFoundError") return "No radio picked. Nothing happened.";
  if (m.name === "InvalidStateError" || m.name === "NetworkError") return "That port is busy. Close other apps or tabs that are using the radio, unplug it, plug it back in and try again.";
  return m.message;
};
