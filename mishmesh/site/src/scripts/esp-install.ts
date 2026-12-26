// What to write to an ESP32-S3, decided from what is already on it.
const TABLE = 0x8000, NVS = 0x9000, OTADATA = 0xe000, APP = 0x10000;

export interface EspFlash {
  readFlash(addr: number, size: number): Promise<Uint8Array>;
  writeFlash(parts: { data: Uint8Array; address: number }[], eraseAll: boolean): Promise<void>;
}

/** The entries of a partition table, as text to compare. Empty when there is none. */
function table(bytes: Uint8Array) {
  let end = 0;
  while (bytes[end] === 0xaa && bytes[end + 1] === 0x50) end += 32;
  return bytes.subarray(0, end).join();
}

export const isMerged = (image: Uint8Array) => image.length > APP && table(image.subarray(TABLE, NVS)) !== "";

/** `askWipe` resolves once the visitor agrees to lose what other firmware left behind. */
export async function installEsp(flash: EspFlash, image: Uint8Array, askWipe: () => Promise<void>) {
  const there = table(await flash.readFlash(TABLE, NVS - TABLE));
  if (!isMerged(image)) {
    if (!there) throw new Error("This radio is empty, so it needs the -merged.bin file.");
    return flash.writeFlash([{ data: image, address: APP }], false);
  }
  if (there === table(image.subarray(TABLE, NVS))) {
    // The gap is NVS, which holds the Bluetooth pairings. Files live past the end of the image.
    return flash.writeFlash([
      { data: image.subarray(0, NVS), address: 0 },
      { data: image.subarray(OTADATA), address: OTADATA },
    ], false);
  }
  if (there) await askWipe();
  return flash.writeFlash([{ data: image, address: 0 }], true);
}
