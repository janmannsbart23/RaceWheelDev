/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Unit tests for js/core.js:  node tests/test_core.mjs
import assert from 'node:assert/strict';
import * as C from '../js/core.js';

let n = 0;
const t = (name, fn) => { fn(); n++; console.log('ok  ', name); };
const rec = (addr, type, bytes) => {
	const b = [bytes.length, addr >> 8, addr & 0xff, type, ...bytes];
	b.push((0x100 - (b.reduce((a, x) => a + x, 0) & 0xff)) & 0xff);
	return ':' + b.map((x) => x.toString(16).padStart(2, '0')).join('').toUpperCase();
};
const h = (s) => Uint8Array.from(s.replace(/\s/g, '').match(/../g), (x) => parseInt(x, 16));

t('AES-128 FIPS-197 C.1', () => {
	assert.equal(C.hex(C.aes128Encrypt(h('000102030405060708090a0b0c0d0e0f'), h('00112233445566778899aabbccddeeff')), ''),
		'69C4E0D86A7B0430D8CDB78070B4C55A');
});
t('AES-CMAC RFC 4493 (0, 16, 40, 64 bytes)', () => {
	const k = h('2b7e151628aed2a6abf7158809cf4f3c');
	const m = h('6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e5130c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710');
	assert.equal(C.hex(C.aesCmac(k, m.subarray(0, 0)), ''), 'BB1D6929E95937287FA37D129B756746');
	assert.equal(C.hex(C.aesCmac(k, m.subarray(0, 16)), ''), '070A16B46B4D4144F79BDD9DD04A287C');
	assert.equal(C.hex(C.aesCmac(k, m.subarray(0, 40)), ''), 'DFA66747DE9AE63030CA32611497C827');
	assert.equal(C.hex(C.aesCmac(k, m), ''), '51F0BEBF7E3B9D92FC49741779363CFE');
});
t('CRC-32 (zlib)', () => assert.equal(C.crc32(new TextEncoder().encode('123456789')), 0xcbf43926));
t('parseKey', () => {
	assert.equal(C.parseKey('00 11 22 33 44 55 66 77 88 99 AA BB CC DD EE FF').length, 16);
	assert.throws(() => C.parseKey('1234'));
});
t('SLCAN encode/decode', () => {
	const f = { id: 0x11440601, ext: true, data: h('0210020000000000') };
	assert.equal(C.encodeSlcan(f), 'T1144060180210020000000000\r');
	const g = C.decodeSlcan('T1144064180650020032000000');
	assert.equal(g.id, 0x11440641);
	assert.equal(C.hex(g.data, ''), '0650020032000000');
	assert.equal(C.decodeSlcan('t4015000102030405').data[4], 4);
	assert.equal(C.decodeSlcan('Z'), null);
});
t('Intel HEX with extended address and gap', () => {
	const hx = [rec(0, 4, [0x08, 0x00]), rec(0x8000, 0, [1, 2, 3, 4]), rec(0x8006, 0, [0xaa, 0xbb]), ':00000001FF'].join('\n');
	const img = C.parseIntelHex(hx);
	assert.equal(img.address, 0x08008000);
	assert.equal(C.hex(img.data, ''), '01020304FFFFAABB');
	assert.throws(() => C.parseIntelHex(rec(0x8000, 0, [1, 2, 3, 4]).slice(0, -2) + '00'));
});
t('STM32 image checks', () => {
	const ok = C.prepareUpdateImage(5, 'app.hex', new TextEncoder().encode([rec(0, 4, [8, 0]), rec(0x8000, 0, [1, 2, 3, 4]), ':00000001FF'].join('\n')));
	assert.equal(ok.address, 0x08008000);
	assert.equal(ok.sendCrc, false);
	assert.throws(() => C.prepareUpdateImage(5, 'boot.hex', new TextEncoder().encode([rec(0, 4, [8, 0]), rec(0, 0, [1, 2, 3, 4]), ':00000001FF'].join('\n'))), /0x8008000/);
});
t('ESP image: chip and revision', () => {
	const b = new Uint8Array(400); b[0] = 0xe9; b[12] = 18; b[15] = 300 & 0xff; b[16] = 300 >> 8; b[17] = 0xff; b[18] = 0xff;
	const info = C.parseEspImage(b);
	assert.equal(info.chip, 'ESP32-P4');
	assert.equal(C.revMatches(info, 301), true);
	assert.equal(C.revMatches(info, 100), false);
	assert.throws(() => C.prepareUpdateImage(6, 'firmware.bin', b), /ESP32-S3/);
	assert.equal(C.prepareUpdateImage(8, 'firmware.bin', b).address, 0);
});
t('block length from 74', () => {
	assert.equal(C.parseMaxBlock(h('742001FA')), 504);
	assert.equal(C.parseMaxBlock(h('7400F0')), 240);
});
t('IDs', () => {
	assert.equal(C.udsRequestId(8, 1), 0x11440801);
	assert.equal(C.flashBroadcastId(6), 0x114406ff);
});
t('ESP32-P4: build selection by revision', () => {
	const es = { chip: 'ESP32-P4', chipRev: { min: 0, max: null } }, r3 = { chip: 'ESP32-P4', chipRev: { min: 300, max: null } };
	assert.equal(C.buildFits(es, 'ESP32-P4', 100), true);
	assert.equal(C.buildFits(r3, 'ESP32-P4', 100), false);
	assert.equal(C.buildFits(es, 'ESP32-P4', 301), false);
	assert.equal(C.buildFits(r3, 'ESP32-P4', 301), true);
	assert.equal(C.buildFits(es, 'ESP32-S3', 0), false);
});
t('STM32 variant of the display wheels (digital / analog clutch)', () => {
	assert.deepEqual(C.stmVariantsFor(3), [3, 5]);
	assert.deepEqual(C.stmVariantsFor(2), [2]);
	assert.deepEqual(C.stmVariantsFor(null), []);
	assert.equal(C.stmVariantFromDid(3, 2), 5);        // clutch firmware <= 1.1.0 reported ADVANCED_GT3
	assert.equal(C.stmVariantFromDid(2, 2), 2);        // a real AdvancedGT3
	assert.equal(C.stmVariantFromDid(3, 5), 5);
	assert.equal(C.stmVariantFromDid(3, 0), null);
	assert.equal(C.stmVariantFromDid(3, null), null);
	assert.equal(C.pickStmVariant(3, null, null), 3);   // nothing known: plain AdvancedDisplayWheel
	assert.equal(C.pickStmVariant(3, 5, null), 5);      // installed clutch firmware
	assert.equal(C.pickStmVariant(3, 3, 5), 5);         // user choice beats the (wrong) installed one
	assert.equal(C.pickStmVariant(3, 3, 2), 3);         // stored value that does not fit is ignored
	assert.equal(C.pickStmVariant(1, null, 5), 1);
});
t('Discovery: wheel MAC from 0x222', () => {
	const fake = { addListener: (fn) => { fake.fn = fn; return () => {}; } };
	let changes = 0;
	const d = new C.Discovery(fake, () => changes++);
	fake.fn({ id: 0x222, ext: false, data: h('03AABBCCDDEEFF03') });
	assert.equal(d.dongle.wheelMac, 'AA:BB:CC:DD:EE:FF');
	fake.fn({ id: 0x222, ext: false, data: h('03AABBCCDDEEFF03') });
	assert.equal(changes, 1);
	fake.fn({ id: 0x222, ext: false, data: h('0100000000000000') });
	assert.equal(d.dongle.wheelMac, null);
	assert.equal(changes, 2);
});

// readDid against a minimal device (single frames)
const didLink = (answer) => {
	const ls = new Set();
	return {
		addListener: (fn) => { ls.add(fn); return () => ls.delete(fn); },
		send: async (f) => {
			const r = answer(f);
			if (r) setTimeout(() => { for (const fn of ls) fn({ id: f.id + C.RX_OFFSET, ext: true, data: r }); }, 5);
			return { ack: Promise.resolve(true) };
		},
	};
};
const stm = { type: 5, nr: 1 };
assert.deepEqual([...await C.readDid(didLink((f) => f.data[1] === 0x22 ? h('0462010005000000') : null), stm, 0x0100)], [5]);
assert.equal(await C.readDid(didLink(() => h('037F223100000000')), stm, 0x0100), null);
assert.equal(await C.readDid(didLink(() => null), stm, 0x0100, 50), null);
n++; console.log('ok   readDid (answer, NRC, timeout)');
console.log(`${n} Tests ok`);
