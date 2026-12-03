/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Tests ohne Oberfläche: Verbindung, DID-Verzeichnis, Einstellungen, 0x2C/0x2A, Update – gegen den Simulator.
// node tests/test_app.mjs   (vorher: npm run sync)
import * as C from '../src/shared/js/core.js';
import { Connection } from '../src/js/connection.js';
import { createSimulator } from '../src/js/sim.js';
import { SETTINGS, CLUTCH_LIVE, DEV } from '../src/js/catalog.js';
import { FirmwareSource } from '../src/js/firmware-source.js';

let ok = 0, fail = 0;
const check = (cond, what) => { if (cond) ok++; else { fail++; console.log(`FEHLER: ${what}`); } };
const store = { d: {}, get(k, def = null) { return k in this.d ? this.d[k] : def; }, set(k, v) { this.d[k] = v; } };

async function wheelTest(variant) {
	const conn = new Connection(store);
	// ohne Funkverluste: die Tests prüfen die Logik, nicht die Wiederholungen
	await conn.connectDemo((o) => createSimulator({ ...o, loss: 0 }), variant);
	await C.sleep(1600);
	const devs = conn.devices();
	const w = conn.wheel();
	check(w && w.variant === variant, `Variante ${variant} erkannt (${w?.variant})`);
	check(devs.some((d) => d.type === DEV.ESP), 'Lenkrad-ESP gefunden');
	check(conn.live.clutch && conn.live.clutch.bite === 42, 'Bitepoint aus 0x401');

	const esp = conn.device(DEV.ESP);
	const dir = await conn.uds.directory(esp);
	check(dir.byDid.has(0x2000) && dir.byDid.get(0x2000).name === 'set_bitepoint', 'Verzeichnis enthält 0x2000');
	const vals = await conn.uds.read(esp, dir.entries);
	check(vals.get(0x2000) === 42 && vals.get(0x2002) === 1500, `Werte gelesen (${vals.get(0x2000)}, ${vals.get(0x2002)})`);

	// Schreiben braucht SecurityAccess: Schlüssel kommt im Demo vom Simulator
	await conn.uds.write(esp, 0x2000, 3 - 2, 55);
	const after = await conn.uds.read(esp, [{ did: 0x2000, type: 1 }]);
	check(after.get(0x2000) === 55, 'Bitepoint geschrieben');
	await C.sleep(200);
	check(conn.live.clutch.bite === 55, '0x401 zeigt neuen Bitepoint');
	let rejected = false;
	try { await conn.uds.write(esp, 0x2000, 1, 150); } catch (e) { rejected = e instanceof C.UdsError && e.nrc === 0x31; }
	check(rejected, 'ungültiger Wert -> NRC 0x31');

	// falscher Schlüssel
	await conn.uds.request(conn.device(DEV.ESP), [0x10, 0x01]);   // Default-Session: wieder gesperrt
	store.d.udsKey = 'FF'.repeat(16);
	let wrong = false;
	try { await conn.uds.write(conn.device(DEV.ESP), 0x2002, 3, 1000); } catch (e) { wrong = /Falscher UDS-Schlüssel/.test(e.message); }
	check(wrong, 'falscher Schlüssel erkannt');
	delete store.d.udsKey;

	if (variant === 5) {
		const stm = conn.device(DEV.STM);
		check(conn.stmVariant === 5, 'STM32-Variante 5 über DID 0x0100');
		const sdir = await conn.uds.directory(stm);
		check(sdir.byDid.has(CLUTCH_LIVE.rawLeft), 'STM32 bietet Rohwerte');
		const got = [];
		const sub = conn.uds.subscribe(stm, [{ did: CLUTCH_LIVE.rawLeft, type: 'u16' }, { did: CLUTCH_LIVE.rawRight, type: 'u16' }], (v) => got.push(v));
		await C.sleep(800);
		check(sub.mode === 'periodic', `Abo periodisch (${sub.mode})`);
		check(got.length >= 8, `periodische Werte kommen (${got.length} in 0,8 s)`);
		check(got.length && got[got.length - 1].get(CLUTCH_LIVE.rawLeft) > 0, 'Rohwert links > 0');
		sub.stop();
		await C.sleep(300);
		const n = got.length;
		await C.sleep(300);
		check(got.length === n, 'nach stop() keine Werte mehr');
		const disp = conn.device(DEV.DISPLAY);
		const ddir = await conn.uds.directory(disp);
		const ds = SETTINGS.filter((s) => s.dev === DEV.DISPLAY);
		check(ds.every((s) => ddir.byDid.has(s.did)), 'alle Display-Einstellungen im Verzeichnis');
		await conn.uds.write(disp, 0x2029, 1, 60);
		check((await conn.uds.read(disp, [{ did: 0x2029, type: 1 }])).get(0x2029) === 60, 'Helligkeit geschrieben');

		// Firmware-Update (Demo-Release) des Displays
		const fw = new FirmwareSource(store);
		fw.loadDemo();
		const prod = fw.productsFor(disp, conn.wheel(), conn.stmVariant)[0];
		const bytes = await fw.fetchFile(prod.update.file);
		const image = C.prepareUpdateImage(disp.type, fw.fileNameFor(prod), bytes);
		let last = 0;
		const t0 = Date.now();
		const res = await C.flashDevice({ link: conn.link, dev: disp, image, key: conn.getKey(), discovery: conn.disc, progress: (d) => { last = d; } });
		check(last === image.data.length, 'Update vollständig übertragen');
		check(res.version === '2.3.1', `Display meldet neue Version (${res.version}) nach ${((Date.now() - t0) / 1000).toFixed(1)} s`);
	} else {
		check(!conn.device(DEV.DISPLAY), 'kein Display');
		const sdir = await conn.uds.directory(conn.device(DEV.STM));
		check(!sdir.byDid.has(0x2010), 'keine Kupplungs-DIDs ohne analoge Wippen');
		// LED-Farbe 0x210
		const sim = conn.sim;
		await conn.send({ id: 0x210, ext: false, data: Uint8Array.of(3, 255, 0, 0) });
		await C.sleep(100);
		check(sim.bus.leds && sim.bus.leds.some((d) => d[0] === 3 && d[1] === 255), '0x210 kommt am Lenkrad an');
	}
	await conn.disconnect();
}

await wheelTest(5);
await wheelTest(1);
console.log(`${ok} Prüfungen OK, ${fail} fehlgeschlagen`);
process.exit(fail ? 1 : 0);
