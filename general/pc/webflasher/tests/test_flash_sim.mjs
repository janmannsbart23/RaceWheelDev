/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Flashing against a simulated link (dongle + radio + UDS bootloader):
//   node tests/test_flash_sim.mjs        (FULL=1 adds a 1.5 % loss run)
// Covers seed/key, 504 byte blocks with FlowControl every 32 CFs (as ISO_TP_RX_BLOCK_SIZE),
// lost radio frames in both directions, wrong key, CRC in 37, and an update that is cancelled
// and then repeated while the device sits in its bootloader without heartbeat.
import assert from 'node:assert/strict';
import * as C from '../js/core.js';

import { makeRig, fakeBootloader } from './sim_rig.mjs';

const KEY = C.parseKey('000102030405060708090A0B0C0D0E0F');
function image(n) {
	const b = new Uint8Array(n);
	for (let i = 0; i < n; i++) b[i] = (i * 7 + (i >> 8)) & 0xff;
	b[0] = 0xe9; b[12] = 9; b[13] = 0; b[17] = 0xff; b[18] = 0xff;
	return C.prepareUpdateImage(6, 'firmware.bin', b);
}

async function run(name, rigOpts, key, expectOk, opts = {}) {
	const rig = makeRig(rigOpts);
	const ecu = fakeBootloader(rig.devLink, { secret: KEY });
	const link = new C.SlcanLink(rig.stream);
	const disc = new C.Discovery(link);
	await C.sleep(700);
	assert.equal(disc.list().length, 1, 'heartbeat detected');
	const img = image(40 * 1024 + 123);
	const logs = [];
	try {
		const res = await C.flashDevice({ link, dev: { type: 6, nr: 1 }, image: img, key, discovery: disc, log: (s) => logs.push(s), opts: { waitForAppMs: 3000, ...opts } });
		assert.ok(expectOk, `${name}: should have failed`);
		assert.equal(C.hex(ecu.st.done.subarray(0, 64)), C.hex(img.data.subarray(0, 64)));
		assert.equal(C.crc32(ecu.st.done), C.crc32(img.data));
		assert.equal(res.version, '1.2.3');
		console.log(`ok   ${name} – ${logs.filter((l) => l.startsWith('Transferred'))[0]}`);
	} catch (e) {
		if (expectOk) { console.log(logs.join('\n')); throw e; }
		console.log(`ok   ${name}: ${e.message}`);
	} finally {
		ecu.stop(); link.close(); disc.close();
	}
}

// cancel during the transfer, heartbeats stop, the device stays listed and can be flashed again
async function cancelAndRetry() {
	const rig = makeRig({});
	const ecu = fakeBootloader(rig.devLink, { secret: KEY });
	const link = new C.SlcanLink(rig.stream);
	const disc = new C.Discovery(link);
	await C.sleep(700);
	const img = image(20 * 1024);
	const signal = { cancelled: false };
	let err = null;
	try {
		await C.flashDevice({ link, dev: { type: 6, nr: 1 }, image: img, key: KEY, discovery: disc, signal,
			progress: (d) => { if (d > 4096) signal.cancelled = true; } });
	} catch (e) { err = e; }
	assert.ok(err instanceof C.CancelledError, 'cancelled');
	assert.ok(err.inBootloader, 'reported as left in bootloader');
	ecu.stop();                                   // no more heartbeats (e.g. lost on the radio link)
	await C.sleep(C.HEARTBEAT_MAX_AGE_MS + 300);
	const dev = disc.list().find((d) => d.type === 6);
	assert.ok(dev && dev.bootloader && dev.stale, 'still listed as "in bootloader"');
	const res = await C.flashDevice({ link, dev, image: img, key: KEY, discovery: disc, opts: { waitForAppMs: 500 } });
	assert.equal(C.crc32(ecu.st.done), C.crc32(img.data));
	assert.equal(res.version, null);              // heartbeat is off in this test
	console.log('ok   cancel, device without heartbeat, flash again');
	link.close(); disc.close();
}

// STM32 (type 5): no CRC-32 in "37" (prepareUpdateImage sets sendCrc=false), address 0x08008000
async function stm32() {
	const rig = makeRig({});
	const ecu = fakeBootloader(rig.devLink, { type: 5, secret: KEY });
	const link = new C.SlcanLink(rig.stream);
	const disc = new C.Discovery(link);
	await C.sleep(700);
	assert.equal(disc.list().length, 1, 'heartbeat detected');
	const data = new Uint8Array(30 * 1024 + 77);
	for (let i = 0; i < data.length; i++) data[i] = (i * 13 + 5) & 0xff;
	const img = C.prepareUpdateImage(5, 'app.bin', data);
	assert.equal(img.sendCrc, false, 'STM32 image does not send a CRC-32 in "37"');
	const logs = [];
	const res = await C.flashDevice({ link, dev: { type: 5, nr: 1 }, image: img, key: KEY, discovery: disc, log: (s) => logs.push(s), opts: { waitForAppMs: 3000 } });
	assert.equal(C.hex(ecu.st.done), C.hex(data), 'transferred bytes match');
	assert.equal(res.version, '1.2.3');
	console.log(`ok   STM32, no CRC in "37" – ${logs.filter((l) => l.startsWith('Transferred'))[0]}`);
	ecu.stop(); link.close(); disc.close();
}

await run('no loss', {}, KEY, true);
await run('no loss, standard profile', {}, KEY, true, C.LINK_PROFILES.standard);
await run('0.3 % loss each way', { lossTx: 0.003, lossRx: 0.003, seed: 7 }, KEY, true);
if (process.env.FULL) await run('1.5 % loss (smaller blocks)', { lossTx: 0.015, lossRx: 0.005, seed: 3 }, KEY, true);
await run('wrong key', {}, C.parseKey('FF'.repeat(16)), false);
await cancelAndRetry();
await stm32();
process.exit(0);
