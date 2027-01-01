import { ESPLoader, Transport } from "./vendor/esptool.js";
import * as img from "./image.js";

const $ = id => document.getElementById(id);
const ELRS = { 3: "3.6.4", 4: "4.1.0" };
const NOMAD = "radiomaster.tx_dual.nomad"; // the only module tested so far, and only on 3.6.4
const NOMAD_IMAGES = { test: "nomad-mesh-10mW-test.bin", mesh: "nomad-mesh.bin", standard: "nomad-standard.bin" };
let modules = [], manifest = {};
const name = m => m.product.replace(/ TX( V\d)?$/, "$1");
const byId = id => modules.find(m => m.id === id);
const byProduct = product => modules.find(m => m.product === product) || (/nomad/i.test(product) ? byId(NOMAD) : undefined);
const choice = () => {
  const board = byId($("board").value), elrs = document.querySelector("[name=elrs]:checked")?.value;
  const kind = board?.mesh === false ? "standard" : document.querySelector("[name=image]:checked").value;
  const tested = board?.id === NOMAD && elrs === "3";
  return { board, elrs, kind, tested, file: tested ? NOMAD_IMAGES[kind] : `elrs-${ELRS[elrs]}-${board?.radio}-${kind}.bin` };
};

let loader, transport, module, busy = false;

const log = line => { $("log").textContent += line + "\n"; $("log").scrollTop = $("log").scrollHeight; };
const terminal = { clean() {}, writeLine: log, write: log };
const say = (msg, kind = "") => { $("status").textContent = msg; $("status").className = kind; };
const progress = (done, total) => { $("bar").hidden = false; $("bar").max = total; $("bar").value = done; };

function refresh() {
  const ready = !!module && !busy;
  $("connect").disabled = busy || !!module || !$("antennas").checked;
  $("disconnect").hidden = !module;
  $("disconnect").disabled = busy;
  $("step-backup").disabled = $("step-choose").disabled = $("step-restore").disabled = !ready;
  const phrase = $("bind-phrase").checked;
  $("phrase").disabled = !phrase;
  const { board, elrs, tested } = choice(), untested = !!board && !!elrs && !tested;
  $("untested").hidden = !untested;
  $("over-limit").hidden = !board?.mesh || board.lowest <= 25;
  if (board) $("over-limit").textContent = `Mesh mode may transmit at more than 25 mW, because this module's lowest calibrated level is ${board.lowest} mW. Measure it before using it on air.`;
  document.querySelectorAll(".mesh-only").forEach(el => { el.hidden = board?.mesh === false; });
  $("no-mesh").hidden = board?.mesh !== false;
  if (board?.mesh === false) $("image-standard").checked = true;
  $("region").hidden = board?.radio === "sx128x";
  const low = Math.max(10, board?.lowest || 10);
  $("note-test").textContent = `Limited to ${low} mW in ExpressLRS, and to ${low > 25 ? "the lowest setting" : `${low} mW`} in mesh mode. Start here and check your setup on the bench.`;
  $("note-mesh").textContent = `Normal ExpressLRS power levels. Mesh mode ${low > 25 ? "uses the lowest setting" : "is limited to 25 mW"}.`;
  $("flash").disabled = !ready || !board || !elrs || (phrase && $("phrase").value.trim().length < 6)
    || (!module.product && !$("is-board").checked) || (untested && !$("accept-untested").checked);
  $("restore").disabled = !ready || !$("restore-file").files.length;
}

/** Run one job at a time and turn failures into advice. */
async function run(job) {
  busy = true; refresh();
  try { await job(); } catch (e) {
    $("bar").hidden = true;
    log(String(e?.stack || e));
    if (e?.name === "NotFoundError") say("No port was chosen.");
    else {
      say(e?.userMessage || `Stopped: ${e?.message || e} Connect again and retry.`, "bad");
      await close();
    }
  }
  busy = false; refresh();
}
const fail = msg => { throw Object.assign(new Error(msg), { userMessage: msg }); };

async function close() {
  module = null;
  $("details").hidden = true;
  try { await transport?.disconnect(); } catch { /* already gone */ }
  transport = loader = null;
}

const read = (at, n, cb) => loader.readFlash(at, n, cb);

async function connect() {
  say("Choose the module's serial port in the browser window.");
  const port = await navigator.serial.requestPort();
  say("Connecting…");
  transport = new Transport(port);
  transport.setDeviceLostCallback(() => { if (module && !busy) { close(); say("The module was unplugged.", "bad"); refresh(); } });
  loader = new ESPLoader({ transport, baudrate: $("slow").checked ? 115200 : 460800, terminal });
  try { await loader.main(); } catch (e) {
    log(String(e));
    fail("Could not connect. Close any other program using the port, try another USB data cable, replug the module, or tick \"Slower connection\".");
  }
  const size = await loader.detectFlashSize();
  if (loader.chip.CHIP_NAME !== "ESP32" || size !== "4MB") fail("This is not a supported module: it needs an ESP32 with 4 MB of flash. Nothing was changed.");
  say("Reading the module's settings…");
  if (await img.sha256(await read(img.PARTITIONS, img.PARTITIONS_LEN)) !== img.PARTITIONS_SHA)
    fail("This module's memory layout is not the one ExpressLRS uses. Nothing was changed.");
  const slot = img.activeSlot(await read(img.OTADATA, 0x2000)), base = img.APP[slot];
  const names = await img.namesOffset((o, n) => read(base + o, n));
  let { product, options } = names === null ? {} : img.parseTrailer(await read(base + names, img.NAMES_LEN + img.OPT_LEN));
  if (product && !byProduct(product)) fail(`This module reports itself as "${product}", which is not in the list of supported modules. Nothing was changed.`);
  let conflict = false;
  if (options) ({ options, conflict } = img.mergeSaved(options, await read(img.SPIFFS, img.SPIFFS_LEN)));
  show({ slot, product, options, conflict });
}

function show(found) {
  module = found;
  const { product, options, conflict } = found, bound = img.validUid(options?.uid) && !conflict;
  $("details").hidden = false;
  $("d-product").textContent = product || "Not recognised";
  $("d-binding").textContent = conflict ? "Could not be read reliably" : bound ? "Binding phrase set" : options ? "No binding phrase set" : "Not found";
  $("keep-note").textContent = conflict ? "Not available: several different saved bindings were found. Enter your phrase instead."
    : options ? "Also keeps WiFi and other saved ExpressLRS settings." : "No ExpressLRS settings were found, so there are none to keep.";
  $("bind-keep").disabled = conflict;
  $(conflict ? "bind-phrase" : "bind-keep").checked = true;
  $("domain").value = [0, 1, 2, 3].includes(options?.domain) ? options.domain : 1;
  $("board").value = product ? byProduct(product).id : "";
  $("board").disabled = !!product;
  document.querySelectorAll("[name=elrs]").forEach(el => { el.checked = false; });
  $("image-test").checked = true;
  $("is-board").checked = $("accept-untested").checked = false;
  $("board-check").hidden = !!product;
  say("Connected. Save a backup before you flash.", "good");
}

async function backup() {
  const out = new Uint8Array(img.FLASH), step = 0x40000;
  say("Saving a backup. This takes about two minutes…");
  for (let at = 0; at < out.length; at += step)
    out.set(await read(at, step, (_, n) => progress(at + n, out.length)), at); // each part is checked against the module's MD5
  const url = URL.createObjectURL(new Blob([out])), a = document.createElement("a");
  a.href = url; a.download = `module-backup-${new Date().toISOString().slice(0, 19).replace(/[-:]/g, "").replace("T", "-")}.bin`;
  a.click(); setTimeout(() => URL.revokeObjectURL(url), 60000);
  say("Backup read and verified. Check that the file is in your downloads folder, and keep it private.", "good");
}

const write = (data, address) => loader.writeFlash({
  fileArray: [{ data, address }], flashMode: "keep", flashFreq: "keep", flashSize: "keep",
  eraseAll: false, compress: true, reportProgress: (_, done, total) => progress(done, total),
});
async function restart() { await loader.after("hard_reset"); await close(); }

async function fetchBytes(name) {
  const r = await fetch(`firmware/${name}`, { cache: "no-cache" });
  if (!r.ok) fail("Could not download the firmware. Nothing was changed.");
  return new Uint8Array(await r.arrayBuffer());
}

async function flash() {
  const { board, kind, file } = choice();
  say("Downloading the firmware…");
  const fetchChecked = async name => {
    const data = await fetchBytes(name);
    if (await img.sha256(data) !== manifest[name]?.sha256) fail("The firmware download was damaged. Nothing was changed. Reload the page and try again.");
    return data;
  };
  const image = await fetchChecked(file), logo = board.logo ? await fetchChecked(board.logo) : null;
  const boot = module.slot ? await fetchBytes("boot_app0.bin") : null;
  const changes = { ...(module.options || {}) };
  if ($("bind-phrase").checked) changes.uid = img.phraseToUid($("phrase").value.trim());
  changes.domain = board.radio === "sx128x" ? 0 : Number($("domain").value); // 2.4 GHz images have a single region
  const data = await img.buildImage(image, board, logo, changes);
  say("Writing the firmware. Do not unplug the module…");
  await write(data, img.APP[0]); // esptool-js compares MD5 afterwards
  if (boot) await write(boot, img.OTADATA); // start the slot just written, only once it has been verified
  await restart();
  say(kind === "standard" ? "Done. The firmware was verified and the module restarted in ExpressLRS."
    : "Done. The firmware was verified and the module restarted. With no radio attached, it changes to mesh mode after about 10 seconds.", "good");
  $("next").hidden = false;
}

async function restore() {
  const data = new Uint8Array(await $("restore-file").files[0].arrayBuffer());
  const parts = data.slice(img.PARTITIONS, img.PARTITIONS + img.PARTITIONS_LEN);
  if (data.length !== img.FLASH || data[0x1000] !== 0xe9 || await img.sha256(parts) !== img.PARTITIONS_SHA) {
    say("That file is not a full module backup. Nothing was changed.", "bad");
    return;
  }
  say("Restoring the backup. Do not unplug the module…");
  await write(data, 0);
  await restart();
  say("Backup restored and verified. The module has restarted.", "good");
}

$("connect").onclick = () => run(connect);
$("disconnect").onclick = () => run(async () => { await restart(); say("Disconnected. The module has restarted."); });
$("backup").onclick = () => run(backup);
$("flash").onclick = () => run(flash);
$("restore").onclick = () => run(restore);
document.querySelectorAll("input,select").forEach(el => el.addEventListener("input", refresh));
addEventListener("beforeunload", e => { if (busy) e.preventDefault(); });
if (!("serial" in navigator)) { $("unsupported").hidden = false; $("antennas").disabled = true; }
refresh();

// The module list, which also fills the table and the menu
(async () => {
  const text = d => new TextDecoder().decode(d), option = (m, group) => group.append(new Option(name(m), m.id));
  manifest = JSON.parse(text(await fetchBytes("manifest.json")));
  const list = await fetchBytes("modules.json");
  if (await img.sha256(list) !== manifest["modules.json"].sha256) throw new Error("modules.json does not match");
  modules = JSON.parse(text(list));
  for (const [mesh, label] of [[true, "With mesh mode"], [false, "ExpressLRS only"]]) {
    const group = Object.assign(document.createElement("optgroup"), { label });
    for (const m of modules.filter(m => m.mesh === mesh)) {
      option(m, group);
      const row = $(mesh ? "list-mesh" : "list-plain").insertRow();
      row.insertCell().textContent = name(m);
      for (const v of [3, 4]) {
        const ok = m.id === NOMAD && v === 3;
        Object.assign(row.insertCell(), { textContent: ok ? "Bench-tested" : "Not tested on hardware", className: ok ? "" : "no" });
      }
    }
    $("board").append(group);
  }
  $("count-plain").textContent = modules.filter(m => !m.mesh).length;
  $("antennas").disabled = !("serial" in navigator);
  refresh();
})().catch(e => { log(String(e)); say("The module list could not be loaded. Reload the page.", "bad"); });
