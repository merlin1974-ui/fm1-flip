// Browser installer for the Waveshare ESP32-S3-Touch-AMOLED-2.06.
// Firmware comes from firmware/waveshare-206; SHA256SUMS there is the only place that lists hashes.
import { ESPLoader, Transport } from '../third_party/esptool-js/bundle.js';

const FIRMWARE = new URL('../firmware/waveshare-206/', import.meta.url);
const FULL = 'fm1-flip-waveshare-206.bin';
const IMAGES = {
  full: { file: FULL, address: 0x0 },
  update: { file: 'fm1-flip-waveshare-206-update.bin', address: 0x10000 },
};
const PARTITION_TABLE = 0x8000;
const PARTITION_TABLE_SIZE = 0xc00;
const MIN_FLASH_MB = 16;

const $ = id => document.getElementById(id);
const log = text => { $('log').textContent += text; };
const terminal = { clean() {}, write: log, writeLine: text => log(text + '\n') };

function status(text, kind = '') {
  $('status').textContent = text;
  $('status').dataset.kind = kind;
  if (kind) log(text + '\n');
}

/** An error whose message is already written for the person using the page. */
class UserError extends Error {}

async function download(name) {
  let response;
  try { response = await fetch(new URL(name, FIRMWARE), { cache: 'no-cache' }); } catch { /* handled below */ }
  if (!response?.ok) throw new UserError(`Could not download ${name}. Nothing was written. Check your connection and try again.`);
  return new Uint8Array(await response.arrayBuffer());
}

async function verifiedImage(name, sums) {
  const expected = sums.split('\n').map(line => line.trim().split(/\s+/)).find(([, file]) => file === name)?.[0];
  const data = await download(name);
  const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', data));
  const actual = Array.from(digest, byte => byte.toString(16).padStart(2, '0')).join('');
  if (actual !== expected) throw new UserError(`${name} does not match its published checksum. Nothing was written. Reload the page and try again.`);
  return data;
}

async function checkBoard(loader, mode, fullImage) {
  if (loader.chip.CHIP_NAME !== 'ESP32-S3') {
    throw new UserError(`This is an ${loader.chip.CHIP_NAME}, not the Waveshare board's ESP32-S3. Nothing was written.`);
  }
  const size = await loader.detectFlashSize();
  if (!size || parseInt(size) < MIN_FLASH_MB || !size.endsWith('MB')) {
    throw new UserError(`This board reports ${size || 'an unknown amount'} of flash. The Waveshare 2.06 has 32 MB, so this looks like a different board. Nothing was written.`);
  }
  if (mode !== 'update') return;
  // An app written without its own partition table would not start.
  const present = await loader.readFlash(PARTITION_TABLE, PARTITION_TABLE_SIZE);
  const wanted = fullImage.subarray(PARTITION_TABLE, PARTITION_TABLE + PARTITION_TABLE_SIZE);
  if (!wanted.every((byte, i) => byte === present[i])) {
    throw new UserError('FM-1 Flip is not on this board yet, so it can’t be updated. Nothing was written. Choose “First installation or repair” and try again.');
  }
}

async function install() {
  const mode = document.querySelector('input[name=mode]:checked').value;
  const { file, address } = IMAGES[mode];
  $('log').textContent = '';
  let port;
  try {
    // Must come first: the browser only shows its device list right after a click.
    port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x303a }] });
  } catch (error) {
    if (error.name !== 'NotFoundError') throw error;
    status('No device was chosen. If the list was empty, repeat step 1 and hold BOOT while you connect USB.', 'error');
    return;
  }

  const transport = new Transport(port);
  let writing = false;
  try {
    status('Downloading firmware…');
    const sums = new TextDecoder().decode(await download('SHA256SUMS'));
    const fullImage = await verifiedImage(FULL, sums);
    const data = file === FULL ? fullImage : await verifiedImage(file, sums);

    status('Connecting to the board…');
    const loader = new ESPLoader({ transport, baudrate: 115200, romBaudrate: 115200, terminal });
    try {
      await loader.main();
    } catch (error) {
      log(`${error}\n`);
      throw new UserError(error.name === 'NetworkError' || error.name === 'InvalidStateError'
        ? 'The USB port could not be opened. Close other programs or tabs that use it, then try again.'
        : 'The board did not answer. Repeat step 1, hold BOOT while you connect USB, then try again.');
    }
    status('Checking the board…');
    await checkBoard(loader, mode, fullImage);

    writing = true;
    $('progress').hidden = false;
    await loader.writeFlash({
      fileArray: [{ data, address }],
      flashMode: 'keep', flashFreq: 'keep', flashSize: 'keep',
      eraseAll: false, compress: true,
      reportProgress(_index, written, total) {
        const percent = Math.floor(100 * written / total);
        $('progress').value = percent;
        status(percent < 100 ? `Installing… ${percent}%. Keep USB connected.` : 'Checking what was written…');
      },
    }); // Reads back an MD5 of the written area and throws if it differs.
    writing = false;
    status('Installed and verified.\nHold PWR until the board is off, then press it once to start.'
      + (mode === 'full' ? '\nOn a first start, choose “Initialize storage” on the board.' : ''), 'done');
  } catch (error) {
    if (error instanceof UserError) throw error;
    log(`${error}\n`);
    throw new UserError(writing
      ? 'The installation stopped before it finished, so the board may not start. Repeat step 1 and install again.'
      : 'The connection to the board was lost. Nothing was written. Repeat step 1 and try again.');
  } finally {
    await transport.disconnect().catch(error => log(`${error}\n`));
  }
}

const warnBeforeLeaving = event => event.preventDefault();

$('install').addEventListener('click', async () => {
  $('install').disabled = $('modes').disabled = true;
  $('progress').hidden = true;
  $('progress').value = 0;
  addEventListener('beforeunload', warnBeforeLeaving);
  try {
    await install();
  } catch (error) {
    status(error instanceof UserError ? error.message : `Something went wrong: ${error.message}`, 'error');
  } finally {
    removeEventListener('beforeunload', warnBeforeLeaving);
    $('install').disabled = $('modes').disabled = false;
  }
});

if (!('serial' in navigator)) {
  $('unsupported').hidden = false;
  $('install').disabled = true;
}
