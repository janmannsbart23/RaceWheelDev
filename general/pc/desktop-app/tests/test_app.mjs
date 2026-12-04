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
import { SETTINGS, CLUTCH_LIVE, DEV, LED_ESP, ledLabel } from '../src/js/catalog.js';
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

	// LED-Farben im Lenkrad-ESP (ab 1.8.0)
	{
		const slots = dir.entries.filter((e) => e.did >= LED_ESP.first && e.did <= LED_ESP.last);
		const want = { 1: 10, 2: 16, 3: 17, 5: 17 }[variant];
		check(dir.byDid.has(LED_ESP.save) && dir.byDid.has(LED_ESP.override) && slots.length === want, `${slots.length} LED-Plätze im ESP-Verzeichnis`);
		check(slots.every((e) => ledLabel(e.name).kind !== 'other'), 'alle LED-Namen bekannt');
		const rd = async (did, type = 'u32') => (await conn.uds.read(esp, [{ did, type }])).get(did);
		const d0 = slots[0].did;
		const def = await rd(d0);
		await conn.uds.write(esp, d0, 'u32', 0x123456);
		check(await rd(d0) === 0x123456 && await rd(LED_ESP.save, 'u8') === 1, 'ESP-LED-Farbe geschrieben, ungespeichert');
		await conn.uds.write(esp, LED_ESP.override, 'u8', 1);
		await conn.uds.write(esp, LED_ESP.save, 'u8', 1);
		check(await rd(LED_ESP.save, 'u8') === 0, 'ESP-LED-Farben gespeichert');
		await conn.uds.write(esp, d0, 'u32', 0x00ff00);
		await conn.uds.write(esp, LED_ESP.save, 'u8', 2);
		check(await rd(d0) === 0x123456 && await rd(LED_ESP.override, 'u8') === 1, 'Verwerfen holt Gespeichertes zurück');
		await conn.uds.write(esp, LED_ESP.save, 'u8', 3);
		check(await rd(d0) === def && await rd(LED_ESP.override, 'u8') === 0, 'Standardfarben');
	}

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
		if (variant === 1) {   // alte Bestückung BasicGT3: SideLeds im STM32
			// Tasten-LED-Farben über UDS (SideLeds.cpp): RAM schreiben, speichern, verwerfen, Standard
			const stm = conn.device(DEV.STM);
			check(sdir.byDid.has(0x1114) && sdir.byDid.has(0x111f), 'LED-DIDs im STM32-Verzeichnis');
			const rd = async (did, type = 'u32') => (await conn.uds.read(stm, [{ did, type }])).get(did);
			await conn.uds.write(stm, 0x1117, 'u32', 0xff0000);
			check(await rd(0x1117) === 0xff0000, 'LED-Farbe geschrieben');
			check(await rd(0x111f, 'u8') === 1, 'Farbe als ungespeichert gemeldet');
			await conn.uds.write(stm, 0x111f, 'u8', 1);
			check(await rd(0x111f, 'u8') === 0, 'Farben gespeichert');
			await conn.uds.write(stm, 0x1117, 'u32', 0x00ff00);
			await conn.uds.write(stm, 0x111f, 'u8', 2);
			check(await rd(0x1117) === 0xff0000, 'Verwerfen holt gespeicherte Farbe zurück');
			await conn.uds.write(stm, 0x111f, 'u8', 3);
			check(await rd(0x1117) === 0x00554a, 'Standardfarben gesetzt');
			let rejected = false;
			try { await conn.uds.write(stm, 0x1117, 'u32', 0x1000000); } catch { rejected = true; }
			check(rejected, 'Wert über 0xFFFFFF abgelehnt');
		}
	}
	await conn.disconnect();
}

await wheelTest(5);
await wheelTest(1);
await wheelTest(2);
console.log(`${ok} Prüfungen OK, ${fail} fehlgeschlagen`);
process.exit(fail ? 1 : 0);
