/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// End-to-end test against an SLCAN simulator over TCP (instead of Web Serial):
//   node tests/e2e_tcp.mjs <port> <type> <nr> <file> <key-hex>
import net from 'node:net';
import fs from 'node:fs';
import * as C from '../js/core.js';

const [port, type, nr, file, keyHex] = process.argv.slice(2);
const sock = net.connect(Number(port), '127.0.0.1');
await new Promise((r) => sock.once('connect', r));
sock.setNoDelay(true);
const stream = {
	write: (u8) => new Promise((r) => sock.write(u8, r)),
	onData: (cb) => sock.on('data', (b) => cb(new Uint8Array(b))),
};
const link = new C.SlcanLink(stream);
await link.open();
const disc = new C.Discovery(link);
await C.sleep(2500);
console.log('Devices:', disc.list().map((d) => `${C.DEVICE_TYPES[d.type]?.name} #${d.nr} v${d.version}${d.bootloader ? ' (BL)' : ''}`).join(', '));
const probe = await C.probeDevices(link);
console.log('TesterPresent:', probe.map((d) => `${d.type}:${d.nr}`).join(' '));
const bytes = new Uint8Array(fs.readFileSync(file));
const img = C.prepareUpdateImage(Number(type), file, bytes);
console.log('Image', img.data.length, 'CRC', C.crc32(img.data).toString(16).toUpperCase());
const t0 = Date.now();
const res = await C.flashDevice({
	link, dev: { type: Number(type), nr: Number(nr) }, image: img, key: keyHex ? C.parseKey(keyHex) : null,
	log: (s) => console.log('  ', s), discovery: disc, opts: { waitForAppMs: 4000 },
	progress: (() => { let last = 0; return (d, t, s) => { if (Date.now() - last > 1500 || d === t) { last = Date.now(); console.log(`   [${Math.round(d / t * 100)}%] ${s}`); } }; })(),
});
console.log('done in', (Date.now() - t0) / 1000, 's', res, 'stats', link.stats);
link.close(); sock.destroy();
