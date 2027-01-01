// Reads and edits the build options ExpressLRS keeps after the app image. Same rules as scripts/copy_binding.py.
import { md5 } from "./vendor/md5.js";

export const APP = [0x10000, 0x1f0000], SLOT = 1966080, FLASH = 0x400000, PARTITIONS = 0x8000, OTADATA = 0xe000;
export const SPIFFS = 0x3d0000, SPIFFS_LEN = 0x20000, NAMES_LEN = 144, OPT_LEN = 512, LAYOUT_LEN = 2048;
// ESP32 partition table used by ExpressLRS and by RadioMaster's original firmware
export const PARTITIONS_LEN = 0xc00, PARTITIONS_SHA = "0a8b5720e7b77ff11f1462458c3a509dee79224e5279898f26d6a2e3ae0517b7";

const u32 = (d, i) => new DataView(d.buffer, d.byteOffset).getUint32(i, true);
const text = d => { const end = d.indexOf(0); return new TextDecoder().decode(end < 0 ? d : d.subarray(0, end)); };
export const sha256 = async d => [...new Uint8Array(await crypto.subtle.digest("SHA-256", d))].map(b => b.toString(16).padStart(2, "0")).join("");

/** Which app slot the bootloader will start: 0 or 1. */
export function activeSlot(otadata) {
  const seq = [u32(otadata, 0), u32(otadata, 0x1000)].map(s => s === 0xffffffff ? 0 : s);
  const top = Math.max(...seq);
  return top ? (top - 1) % 2 : 0;
}

/** Offset of the device names and options that follow the app, or null. `read(offset, length)` is relative to the app. */
export async function namesOffset(read) {
  const head = await read(0, 24);
  if (head[0] !== 0xe9 || head[1] > 16) return null;
  let pos = 24;
  for (let i = 0; i < head[1]; i++) {
    pos += 8 + u32(await read(pos, 8), 4);
    if (pos > SLOT) return null;
  }
  pos = (pos + 16) & ~15;
  return pos + (head[23] ? 32 : 0);
}

/** Product name and options from the bytes at namesOffset. */
export function parseTrailer(d) {
  let options = null;
  try { options = JSON.parse(text(d.subarray(NAMES_LEN, NAMES_LEN + OPT_LEN))); } catch { /* not ExpressLRS */ }
  return { product: options ? text(d.subarray(0, 128)) : "", options };
}

/** Add settings saved from the module's own web page. Sets `conflict` if copies with different binding IDs are found. */
export function mergeSaved(options, spiffs) {
  const raw = new TextDecoder("latin1").decode(spiffs), ids = new Set();
  let merged = { ...options };
  for (const [json] of raw.matchAll(/\{"[^{}]{10,500}\}/g)) {
    try {
      const saved = JSON.parse(json);
      if (saved["flash-discriminator"] !== options["flash-discriminator"]) continue;
      ids.add(JSON.stringify(saved.uid));
      merged = { ...merged, ...saved };
    } catch { /* partly overwritten page */ }
  }
  return { options: merged, conflict: ids.size > 1 };
}

export const validUid = uid => Array.isArray(uid) && uid.length === 6 && uid.every(b => Number.isInteger(b) && b >= 0 && b < 256);
export const phraseToUid = phrase => [...md5(new TextEncoder().encode(`-DMY_BINDING_PHRASE="${phrase}"`)).subarray(0, 6)];

/** The image for one module: the shared code, then the module's names, options, pin layout and logo, as ExpressLRS stores them. */
export async function buildImage(image, module, logo, changes) {
  const names = await namesOffset(async (o, n) => image.subarray(o, o + n)), bytes = s => new TextEncoder().encode(s);
  const { options } = parseTrailer(image.subarray(names));
  // A fresh discriminator, so settings saved by another build are not mistaken for this one's
  const merged = { ...options, ...changes, "flash-discriminator": crypto.getRandomValues(new Uint32Array(1))[0] || 1 };
  const parts = [[bytes(module.product), 128], [bytes(module.lua), 16], [bytes(JSON.stringify(merged)), OPT_LEN], [bytes(module.layout), LAYOUT_LEN]];
  const out = new Uint8Array(names + NAMES_LEN + OPT_LEN + LAYOUT_LEN + (logo?.length || 0));
  out.set(image.subarray(0, names));
  let at = names;
  for (const [data, size] of parts) {
    if (data.length > size || (size > 16 && data.length === size) || out.length > SLOT) throw new Error("The settings do not fit in the image.");
    out.set(data, at); at += size;
  }
  if (logo) out.set(logo, at);
  return out;
}
