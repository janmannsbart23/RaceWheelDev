/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Simulated link for tests: dongle (SLCAN, acknowledgements, radio loss) + UDS bootloader
import * as C from '../js/core.js';

/** both ends of a link: PC side (SLCAN bytes) and device side (frames) */
export function makeRig({ lossTx = 0, lossRx = 0, seed = 1 } = {}) {
	let rnd = seed;
	const rand = () => ((rnd = (rnd * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff);
	let pcCb = null;
	const devListeners = new Set();
	const toPc = (s) => setTimeout(() => pcCb && pcCb(new TextEncoder().encode(s)), 0);
	const dongle = { lineBuf: '' };
	const stream = {
		onData: (cb) => { pcCb = cb; },
		write: async (u8) => {
			for (const b of u8) {
				if (b !== 13) { dongle.lineBuf += String.fromCharCode(b); continue; }
				const line = dongle.lineBuf; dongle.lineBuf = '';
				const f = C.decodeSlcan(line);
				if (!f) { toPc('\r'); continue; }
				toPc(f.ext ? 'Z\r' : 'z\r');
				if (rand() >= lossTx) setTimeout(() => devListeners.forEach((fn) => fn(f)), 1);
			}
		},
	};
	// device side as "link" for IsoTp
	const devLink = {
		addListener: (fn) => { devListeners.add(fn); return () => devListeners.delete(fn); },
		send: async (f) => { if (rand() >= lossRx) toPc(C.encodeSlcan(f)); return { ack: Promise.resolve(true) }; },
	};
	return { stream, devLink };
}

/** UDS bootloader like the ESP32_Library one (simplified) */
export function fakeBootloader(devLink, { type = 6, nr = 1, secret, blockLen = 504 }) {
	const req = C.udsRequestId(type, nr);
	const tp = new C.IsoTp(devLink, req + C.RX_OFFSET, req, { rxBlockSize: 32 });
	const st = { session: 1, unlocked: false, seed: null, image: null, ctr: 0, done: null, inBoot: false, ver: [1, 0, 0] };
	const hb = setInterval(() => {
		devLink.send({ id: C.HB_BASE + (type << 8) + nr, ext: true, data: Uint8Array.of(0, st.inBoot ? 0x10 : 0, type, nr, ...st.ver, 2) });
	}, 300);
	(async () => {
		for (;;) {
			const r = await tp.receive(60000);
			if (!r) continue;
			const nrc = (n) => tp.send(Uint8Array.of(0x7f, r[0], n));
			const sid = r[0];
			if (sid === 0x10) {
				if (!st.inBoot) { await nrc(0x78); await C.sleep(400); st.inBoot = true; }
				st.session = r[1]; st.unlocked = false;
				await tp.send(Uint8Array.of(0x50, r[1], 0, 0x32, 1, 0xf4));
			} else if (sid === 0x27 && r[1] === 1) {
				st.seed = Uint8Array.from({ length: 16 }, (_, i) => (i * 37 + 11) & 0xff);
				await tp.send(Uint8Array.of(0x67, 1, ...st.seed));
			} else if (sid === 0x27 && r[1] === 2) {
				const ok = st.seed && C.hex(r.subarray(2)) === C.hex(C.aesCmac(secret, st.seed));
				st.seed = null;
				if (ok) { st.unlocked = true; await tp.send(Uint8Array.of(0x67, 2)); } else await nrc(0x35);
			} else if (sid === 0x34) {
				if (!st.unlocked) { await nrc(0x33); continue; }
				const size = new DataView(r.buffer, r.byteOffset).getUint32(7);
				st.image = []; st.ctr = 0; st.size = size;
				await tp.send(Uint8Array.of(0x74, 0x20, (blockLen + 2) >> 8, (blockLen + 2) & 0xff));
			} else if (sid === 0x36) {
				if (r[1] === st.ctr) { await nrc(0x73); continue; }                  // repeated block
				if (r[1] !== ((st.ctr + 1) & 0xff)) { await nrc(0x73); continue; }
				st.ctr = r[1]; st.image.push(r.slice(2));
				await tp.send(Uint8Array.of(0x76, r[1]));
			} else if (sid === 0x37) {
				const all = new Uint8Array(st.size); let p = 0;
				for (const c of st.image) { all.set(c, p); p += c.length; }
				// ESP sends a CRC-32 (37 <4 bytes>), STM32 just "37" and relies on the block transfer alone
				if (r.length >= 5) {
					const crc = new DataView(r.buffer, r.byteOffset).getUint32(1);
					if (crc !== C.crc32(all)) { await nrc(0x72); continue; }
				}
				if (p !== st.size) { await nrc(0x72); continue; }
				st.done = all;
				await tp.send(Uint8Array.of(0x77));
			} else if (sid === 0x11) {
				await tp.send(Uint8Array.of(0x51, 1));
				st.inBoot = false; st.ver = [1, 2, 3];
			} else if (sid === 0x3e) {
				await tp.send(Uint8Array.of(0x7e, 0));
			} else await nrc(0x11);
		}
	})();
	return { st, stop: () => clearInterval(hb) };
}

