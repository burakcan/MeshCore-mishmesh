const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];

/** RGBA to what the panel shows: RGB565, high byte first, dithered so skies do not band. */
export function to565(rgba: ArrayLike<number>, w: number, h: number) {
  const out = new Uint8Array(w * h * 2);
  for (let y = 0, i = 0; y < h; y++) for (let x = 0; x < w; x++, i++) {
    const d = (BAYER[(y & 3) * 4 + (x & 3)] + 0.5) / 16 - 0.5;
    const c = (v: number, top: number) => Math.max(0, Math.min(top, Math.round((v / 255) * top + d)));
    const v = (c(rgba[i * 4], 31) << 11) | (c(rgba[i * 4 + 1], 63) << 5) | c(rgba[i * 4 + 2], 31);
    out[i * 2] = v >> 8; out[i * 2 + 1] = v & 255;
  }
  return out;
}

/** Fills the canvas with the middle of the picture. */
export function cover(canvas: HTMLCanvasElement, img: ImageBitmap) {
  const { width: w, height: h } = canvas, g = canvas.getContext("2d", { willReadFrequently: true })!;
  const k = Math.max(w / img.width, h / img.height);
  g.fillStyle = "#000";
  g.fillRect(0, 0, w, h);
  g.imageSmoothingQuality = "high";
  g.drawImage(img, (w - img.width * k) / 2, (h - img.height * k) / 2, img.width * k, img.height * k);
}
export const pixels = (c: HTMLCanvasElement) => to565(c.getContext("2d")!.getImageData(0, 0, c.width, c.height).data, c.width, c.height);
