/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * uds.js – Diagnose-Anfragen an laufende Geräte (nicht der Flash-Ablauf, der steht in core.js)
 *
 * Alle Anfragen laufen nacheinander (eine Warteschlange je Verbindung): über den Funk passt immer nur
 * eine ISO-TP-Übertragung gleichzeitig sauber durch, und die Antwort-IDs der Geräte sind fest.
 *
 * DID-Verzeichnis (ESP32_Library / STM32_Library, CDidServices):
 *   22 FD00  -> FD00 count(2, BE) version(1)
 *   22 FD01+i -> FD01+i did(2, BE) type(1) access(1) len(1) name(len)
 * Werte: Größe nach Typ, little endian (memcpy der Variablen im Gerät).
 */
import * as C from '../shared/js/core.js';

export const TYPE_INFO = {
	0: { id: 'bool', size: 1 }, 1: { id: 'u8', size: 1 }, 2: { id: 'i8', size: 1 }, 3: { id: 'u16', size: 2 },
	4: { id: 'i16', size: 2 }, 5: { id: 'u32', size: 4 }, 6: { id: 'i32', size: 4 }, 7: { id: 'u64', size: 8 },
	8: { id: 'i64', size: 8 }, 9: { id: 'f32', size: 4 }, 10: { id: 'f64', size: 8 },
};
const TYPE_BY_ID = Object.fromEntries(Object.entries(TYPE_INFO).map(([k, v]) => [v.id, { code: +k, ...v }]));
export const ACCESS = { READ: 0x01, WRITE: 0x02, WRITE_OPEN: 0x04 };
export const DIR_INFO = 0xfd00;
export const DIR_FIRST = 0xfd01;

export function typeSize(t) { return (typeof t === 'number' ? TYPE_INFO[t] : TYPE_BY_ID[t])?.size ?? 0; }
export function typeId(t) { return typeof t === 'number' ? TYPE_INFO[t]?.id : t; }

export function decodeValue(type, u8) {
	const t = typeId(type);
	const dv = new DataView(u8.buffer, u8.byteOffset, u8.byteLength);
	switch (t) {
		case 'bool': return u8[0] !== 0;
		case 'u8': return u8[0];
		case 'i8': return dv.getInt8(0);
		case 'u16': return dv.getUint16(0, true);
		case 'i16': return dv.getInt16(0, true);
		case 'u32': return dv.getUint32(0, true);
		case 'i32': return dv.getInt32(0, true);
		case 'u64': return dv.getBigUint64(0, true);
		case 'i64': return dv.getBigInt64(0, true);
		case 'f32': return dv.getFloat32(0, true);
		case 'f64': return dv.getFloat64(0, true);
		default: return C.hex(u8);
	}
}

export function encodeValue(type, v) {
	const t = typeId(type);
	const u8 = new Uint8Array(typeSize(t));
	const dv = new DataView(u8.buffer);
	switch (t) {
		case 'bool': u8[0] = v ? 1 : 0; break;
		case 'u8': u8[0] = Number(v) & 0xff; break;
		case 'i8': dv.setInt8(0, Number(v)); break;
		case 'u16': dv.setUint16(0, Number(v), true); break;
		case 'i16': dv.setInt16(0, Number(v), true); break;
		case 'u32': dv.setUint32(0, Number(v) >>> 0, true); break;
		case 'i32': dv.setInt32(0, Number(v), true); break;
		case 'u64': dv.setBigUint64(0, BigInt(v), true); break;
		case 'i64': dv.setBigInt64(0, BigInt(v), true); break;
		case 'f32': dv.setFloat32(0, Number(v), true); break;
		case 'f64': dv.setFloat64(0, Number(v), true); break;
		default: throw new Error(`Typ ${type} kann nicht geschrieben werden`);
	}
	return u8;
}

export class UdsService {
	/**
	 * conn: Connection (link, getKey())
	 */
	constructor(conn) {
		this.conn = conn;
		this.chain = Promise.resolve();
		this.directories = new Map();   // `${type}:${nr}` -> { entries, byDid, version }
		this.paused = false;            // während eines Firmware-Updates
	}

	_queue(fn) {
		const p = this.chain.then(fn, fn);
		this.chain = p.catch(() => {});
		return p;
	}

	/** eine UDS-Anfrage; Wiederholung bei Zeitüberschreitung (Funkverlust), nicht bei negativer Antwort */
	request(dev, bytes, { timeoutMs = 1200, tries = 2, accept = null } = {}) {
		return this._queue(async () => {
			if (this.paused) throw new Error('Firmware-Update läuft');
			const link = this.conn.link;
			if (!link) throw new Error('Nicht verbunden');
			const reqId = C.udsRequestId(dev.type, dev.nr);
			for (let i = 0; ; i++) {
				const tp = new C.IsoTp(link, reqId, reqId + C.RX_OFFSET, { timeoutMs, stMinMs: 2 });
				const uds = new C.UdsClient(tp, { p2Ms: timeoutMs, p2StarMs: 6000 });
				try {
					return await uds.request(Uint8Array.from(bytes), { accept });
				} catch (e) {
					if (e instanceof C.UdsError || i + 1 >= tries) throw e;
					await C.sleep(150);
				} finally {
					tp.close();
				}
			}
		});
	}

	/** DID-Verzeichnis lesen (gecacht je Gerät und Firmware-Version) */
	async directory(dev, { force = false } = {}) {
		const k = `${dev.type}:${dev.nr}`;
		const cached = this.directories.get(k);
		if (!force && cached && cached.fw === dev.version) return cached;
		let info;
		try {
			info = await this.request(dev, [0x22, 0xfd, 0x00], { accept: (r) => r[1] === 0xfd && r[2] === 0x00 });
		} catch (e) {
			const res = { fw: dev.version, entries: [], byDid: new Map(), unsupported: true, error: e.message };
			this.directories.set(k, res);
			return res;
		}
		const count = (info[3] << 8) | info[4];
		const entries = [];
		let missing = [];
		for (let i = 0; i < count && i < 0xfe; i++) missing.push(DIR_FIRST + i);
		// zwei Durchgänge: was beim ersten Mal über Funk verloren ging, wird am Ende nochmal gelesen
		for (let pass = 0; pass < 2 && missing.length; pass++) {
			const again = [];
			for (const d of missing) {
				try {
					const r = await this.request(dev, [0x22, d >> 8, d & 0xff], { accept: (x) => ((x[1] << 8) | x[2]) === d });
					const did = (r[3] << 8) | r[4];
					const type = r[5], access = r[6], len = r[7];
					const name = new TextDecoder().decode(r.subarray(8, 8 + len));
					entries.push({ did, type, typeId: typeId(type), size: typeSize(type), access, name });
				} catch (e) {
					if (e instanceof C.UdsError) continue;   // Eintrag gibt es nicht
					again.push(d);
				}
			}
			missing = again;
		}
		entries.sort((a, b) => a.did - b.did);
		const res = { fw: dev.version, entries, byDid: new Map(entries.map((e) => [e.did, e])), version: info[5], incomplete: missing.length > 0 };
		this.directories.set(k, res);
		return res;
	}

	/**
	 * Mehrere DIDs lesen. sizes: Map did -> Bytes (aus dem Verzeichnis oder dem Katalog).
	 * Ergebnis: Map did -> Uint8Array (fehlende DIDs fehlen). Mehrere DIDs je Anfrage, wenn die Größen bekannt sind.
	 */
	async readRaw(dev, dids, sizes = new Map(), { batch = 4 } = {}) {
		const out = new Map();
		const known = dids.filter((d) => sizes.has(d));
		const unknown = dids.filter((d) => !sizes.has(d));
		for (let i = 0; i < known.length; i += batch) {
			const part = known.slice(i, i + batch);
			const req = [0x22];
			for (const d of part) req.push(d >> 8, d & 0xff);
			let r;
			try {
				r = await this.request(dev, req);
			} catch (e) {
				if (e instanceof C.UdsError && e.nrc === 0x31) continue;   // keine davon bekannt
				throw e;
			}
			let p = 1;
			while (p + 2 <= r.length) {
				const did = (r[p] << 8) | r[p + 1];
				const n = sizes.get(did);
				if (n == null || p + 2 + n > r.length) break;
				out.set(did, r.slice(p + 2, p + 2 + n));
				p += 2 + n;
			}
		}
		for (const d of unknown) {
			try {
				const r = await this.request(dev, [0x22, d >> 8, d & 0xff], { accept: (x) => ((x[1] << 8) | x[2]) === d });
				out.set(d, r.slice(3));
			} catch (e) {
				if (!(e instanceof C.UdsError)) throw e;
			}
		}
		return out;
	}

	/** DIDs lesen und nach Typ dekodieren: Map did -> Wert */
	async read(dev, entries) {
		const sizes = new Map(entries.map((e) => [e.did, e.size ?? typeSize(e.type)]));
		const raw = await this.readRaw(dev, entries.map((e) => e.did), sizes);
		const out = new Map();
		for (const e of entries) if (raw.has(e.did)) out.set(e.did, decodeValue(e.type, raw.get(e.did)));
		return out;
	}

	/** DID schreiben; verlangt das Gerät SecurityAccess (NRC 0x33), wird entsperrt und wiederholt */
	async write(dev, did, type, value) {
		const data = encodeValue(type, value);
		const req = [0x2e, did >> 8, did & 0xff, ...data];
		try {
			return await this.request(dev, req, { tries: 1 });
		} catch (e) {
			if (!(e instanceof C.UdsError) || e.nrc !== 0x33) throw e;
		}
		await this.unlock(dev);
		return this.request(dev, req, { tries: 1 });
	}

	/** Extended Session + Seed/Key (AES-128-CMAC mit dem UDS-Schlüssel) */
	async unlock(dev) {
		try {
			await this.request(dev, [0x10, 0x03]);
		} catch (e) {
			if (!(e instanceof C.UdsError)) throw e;   // ohne Extended Session weiter versuchen
		}
		const seedResp = await this.request(dev, [0x27, 0x01]);
		const seed = seedResp.subarray(2);
		if (!seed.length || seed.every((b) => b === 0)) return;   // schon entsperrt
		const key = this.conn.getKey();
		if (!key) throw new Error('Das Gerät verlangt den UDS-Schlüssel (App-Einstellungen → UDS-Schlüssel oder Firmware-Quelle laden)');
		try {
			await this.request(dev, [0x27, 0x02, ...C.aesCmac(key, seed)], { tries: 1 });
		} catch (e) {
			if (e instanceof C.UdsError && e.nrc === 0x35) throw new Error('Falscher UDS-Schlüssel – die Firmware wurde mit einem anderen Schlüssel gebaut');
			throw e;
		}
	}

	/** ECU-Reset (11 01) */
	reset(dev) { return this.request(dev, [0x11, 0x01], { tries: 1, timeoutMs: 2000 }); }

	/** Fehlerspeicher lesen: 19 02 FF -> [{code, status}] (falls die Firmware CDtcServices hat) */
	async readDtcs(dev) {
		const r = await this.request(dev, [0x19, 0x02, 0xff]);
		const out = [];
		for (let p = 3; p + 4 <= r.length; p += 4) {
			out.push({ code: (r[p] << 16) | (r[p + 1] << 8) | r[p + 2], status: r[p + 3] });
		}
		return out;
	}

	clearDtcs(dev) { return this.request(dev, [0x14, 0xff, 0xff, 0xff]); }

	/**
	 * Werte laufend beobachten. cb(Map did -> Wert) bei jedem neuen Stand. Ergebnis: stop().
	 *
	 * Bevorzugt periodisch (docs/settings-dids.md, "Periodische Daten"): 2C 01 F2nn definiert einen
	 * Sammel-DID aus den gewünschten DIDs, 2A 03 nn startet ihn (fast). Das Gerät sendet dann von selbst
	 * auf PERIODIC_ID (Antwort-ID + 0x40) einen Single Frame [nn, Daten …] (höchstens 7 Byte).
	 * Kann das Gerät 0x2C/0x2A nicht (NRC 0x11) oder passen die Daten nicht in 7 Byte: Polling mit 0x22.
	 */
	subscribe(dev, entries, cb, { intervalMs = 200 } = {}) {
		const state = { stop: false, mode: 'poll', timer: null, unsub: null };
		const values = new Map();
		const total = entries.reduce((a, e) => a + (e.size ?? typeSize(e.type)), 0);
		const pdid = 0xf200 | (PERIODIC_SLOT_BASE + (this._slot = ((this._slot ?? 0) + 1) % 16));

		const startPeriodic = async () => {
			if (total > 7 || this.noPeriodic?.has(`${dev.type}:${dev.nr}`)) return false;
			// alte Definition dieses Slots löschen (2C 01 hängt sonst an), Fehler egal
			await this.request(dev, [0x2c, 0x03, pdid >> 8, pdid & 0xff], { tries: 1 }).catch(() => {});
			const def = [0x2c, 0x01, pdid >> 8, pdid & 0xff];
			for (const e of entries) def.push(e.did >> 8, e.did & 0xff, 1, e.size ?? typeSize(e.type));
			try {
				await this.request(dev, def, { tries: 1 });
				await this.request(dev, [0x2a, 0x03, pdid & 0xff], { tries: 1 });
			} catch (e) {
				if (e instanceof C.UdsError && (e.nrc === 0x11 || e.nrc === 0x7f)) {
					(this.noPeriodic ??= new Set()).add(`${dev.type}:${dev.nr}`);
				}
				return false;
			}
			const id = periodicId(dev.type, dev.nr);
			state.unsub = this.conn.link.addListener((f) => {
				if (!f.ext || f.id !== id || f.data[0] !== (pdid & 0xff)) return;
				let p = 1;
				for (const e of entries) {
					const n = e.size ?? typeSize(e.type);
					values.set(e.did, decodeValue(e.type, f.data.subarray(p, p + n)));
					p += n;
				}
				cb(new Map(values));
			});
			state.mode = 'periodic';
			// das Gerät beendet periodische Daten nach S3 ohne TesterPresent: am Leben halten
			state.timer = setInterval(() => { this.request(dev, [0x3e, 0x00], { tries: 1 }).catch(() => {}); }, 2000);
			return true;
		};

		const poll = async () => {
			while (!state.stop) {
				const t0 = Date.now();
				try {
					const v = await this.read(dev, entries);
					if (state.stop) break;
					for (const [k, x] of v) values.set(k, x);
					cb(new Map(values));
				} catch (e) { /* Funk weg: weiter versuchen */ }
				await C.sleep(Math.max(20, intervalMs - (Date.now() - t0)));
			}
		};

		(async () => {
			if (!(await startPeriodic()) && !state.stop) poll();
		})();

		return {
			get mode() { return state.mode; },
			stop: () => {
				state.stop = true;
				if (state.timer) clearInterval(state.timer);
				if (state.unsub) {
					state.unsub();
					this.request(dev, [0x2a, 0x04, pdid & 0xff], { tries: 1 }).catch(() => {});
				}
			},
		};
	}
}

/* Periodische Single Frames: eigene ID, damit sie den ISO-TP-Antworten nicht in die Quere kommen */
export const PERIODIC_OFFSET = 0x80;
export const PERIODIC_SLOT_BASE = 0xe0;   // Sammel-DIDs 0xF2E0..0xF2EF gehören der App
export const periodicId = (type, nr) => (C.udsRequestId(type, nr) + PERIODIC_OFFSET) >>> 0;
