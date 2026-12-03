/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * connection.js – Verbindung zum Dongle (Web Serial) oder zum Demo-Simulator
 *
 * Hält den Live-Zustand, den der Lenkrad-ESP ohnehin über Funk schickt (keine Anfragen nötig):
 *   0x400 Tastenmaske (64 Bit LE)    0x401 Kupplung links/rechts/kombiniert, Bitepoint, Variante, Version
 *   0x222 Dongle-Status              0x223 Dongle-MAC/Version      0x225 Dongle-Diagnose
 *   0x1144F0TT|NN Heartbeats (Discovery aus core.js)
 */
import * as C from '../shared/js/core.js';
import { UdsService } from './uds.js';
import { DEV, wheelFor } from './catalog.js';

export class Connection extends EventTarget {
	constructor(store) {
		super();
		this.store = store;
		this.link = null;
		this.disc = null;
		this.kind = null;           // 'serial' | 'demo'
		this.port = null;
		this.sim = null;
		this.uds = new UdsService(this);
		this.fw = null;                // FirmwareSource: Schlüssel aus dem Release
		this.stmVariant = null;
		this.resetLive();
	}

	resetLive() {
		this.live = {
			buttons: 0n, buttonsAt: 0,
			clutch: null,               // {left, right, combined, bite, variant, version, at}
			dongle: null,               // {flags, radioOk, wheelKnown, wheelMac, at}
			dongleInfo: null,           // {mac, fwMajor, schema}
			dongleDiag: null,
			frames: 0, framesPerSec: 0,
			byId: new Map(),            // id -> {count, last, data}
		};
		this._fpsCount = 0;
	}

	get connected() { return !!this.link; }

	getKey() {
		const own = (this.store.get('udsKey') || '').trim();
		const k = own || (this.kind === 'demo' ? this.sim?.key : this.fw?.manifest?.udsKey) || null;
		try { return k ? (k instanceof Uint8Array ? k : C.parseKey(k)) : null; } catch (e) { return null; }
	}

	_emit(type, detail) { this.dispatchEvent(new CustomEvent(type, { detail })); }

	_attach(stream, kind) {
		this.kind = kind;
		this.resetLive();
		this.link = new C.SlcanLink(stream);
		this.disc = new C.Discovery(this.link, () => { this._onDevices(); });
		this.link.addListener((f) => this._onFrame(f));
		this._fpsTimer = setInterval(() => {
			this.live.framesPerSec = this._fpsCount;
			this._fpsCount = 0;
			this._emit('tick');
			this._autoProbe();
		}, 1000);
		this._startedAt = Date.now();
	}

	/** Web Serial: Port wählen lassen (Electron zeigt die Liste über rwHost.onSerialPorts) */
	async connectSerial(port) {
		await port.open({ baudRate: 115200, bufferSize: 65536 });
		this.port = port;
		const writer = port.writable.getWriter();
		let onData = null;
		this._writer = writer;
		this._attach({ write: (u8) => writer.write(u8), onData: (cb) => { onData = cb; } }, 'serial');
		(async () => {
			this._reader = port.readable.getReader();
			try {
				for (;;) {
					const { value, done } = await this._reader.read();
					if (done) break;
					if (value && onData) onData(value);
				}
			} catch (e) {
				this._emit('log', `Verbindung zum Dongle verloren (${e.message})`);
			} finally {
				this.disconnect(true);
			}
		})();
		await this.link.open();
		this._emit('state');
	}

	async connectDemo(createSim, wheelVariant) {
		this.sim = createSim({ wheel: wheelVariant });
		this._attach(this.sim.stream, 'demo');
		await this.link.open();
		this._emit('state');
	}

	async disconnect(lost = false) {
		if (!this.link) return;
		const { link, disc, _reader: reader, _writer: writer, port, sim } = this;
		this.link = null; this.disc = null; this._reader = null; this._writer = null; this.port = null; this.sim = null;
		clearInterval(this._fpsTimer);
		link.close(); disc.close();
		if (sim) sim.close();
		try { if (!lost) await reader?.cancel(); } catch (e) { /* */ }
		try { reader?.releaseLock(); } catch (e) { /* */ }
		try { writer?.releaseLock(); } catch (e) { /* */ }
		try { await port?.close(); } catch (e) { /* */ }
		this.kind = null;
		this.stmVariant = null;
		this.uds.directories.clear();
		this._emit('state');
	}

	send(frame) { return this.link ? this.link.send(frame) : Promise.resolve(null); }

	_onFrame(f) {
		const L = this.live;
		L.frames++; this._fpsCount++;
		const s = L.byId.get(f.id) || { count: 0, ext: f.ext };
		s.count++; s.last = Date.now(); s.data = f.data;
		L.byId.set(f.id, s);
		if (f.ext) return;
		const d = f.data;
		if (f.id === 0x400 && d.length >= 8) {
			let v = 0n;
			for (let i = 7; i >= 0; i--) v = (v << 8n) | BigInt(d[i]);
			L.buttons = v; L.buttonsAt = Date.now();
		} else if (f.id === 0x401 && d.length >= 5) {
			L.clutch = { left: d[0], right: d[1], combined: d[2], bite: d[3], variant: d[4],
				version: d.length >= 8 ? `${d[5]}.${d[6]}.${d[7]}` : null, at: Date.now() };
		} else if (f.id === 0x222 && d.length >= 1) {
			L.dongle = { flags: d[0], radioOk: !!(d[0] & 1), wheelKnown: !!(d[0] & 2), hid: !!(d[0] & 4),
				wheelMac: (d[0] & 2) && d.length >= 7 ? C.hex(d.subarray(1, 7), ':') : null, at: Date.now() };
		} else if (f.id === 0x223 && d.length >= 8) {
			L.dongleInfo = { mac: C.hex(d.subarray(0, 6), ':'), fwMajor: d[6], schema: d[7] };
		} else if (f.id === 0x225 && d.length >= 8) {
			L.dongleDiag = { flags: d[0], maxLoopMs: d[1], usbDropped: d[2] | (d[3] << 8), slcanErr: d[4] | (d[5] << 8),
				closed: d[6], toPcDropped: d[7] };
		}
	}

	_onDevices() {
		// STM32 eines Display-Rads: Variante (digital / analoge Kupplung) aus DID 0x0100
		const stm = this.devices().find((x) => x.type === DEV.STM && !x.bootloader);
		if (stm && this.stmVariant == null && !this._stmReading) {
			this._stmReading = true;
			// über die Warteschlange: gleiche Antwort-ID wie alle anderen Anfragen an das STM32
			this.uds.readRaw(stm, [C.DID_WHEEL_VARIANT], new Map([[C.DID_WHEEL_VARIANT, 1]])).then((r) => {
				const v = r.get(C.DID_WHEEL_VARIANT);
				if (v && v.length) { this.stmVariant = C.stmVariantFromDid(this.live.clutch?.variant ?? this.disc?.variant, v[0]) ?? v[0]; this._emit('devices'); }
			}).catch(() => {}).finally(() => { this._stmReading = false; });
		}
		this._emit('devices');
	}

	/** solange kein Gerät zu sehen ist: alle 5 s TesterPresent (findet auch Bootloader ohne Heartbeat) */
	async _autoProbe() {
		if (!this.link || this.uds.paused || this._probing) return;
		if (this.devices().length || Date.now() - (this._lastProbe || 0) < 5000 || Date.now() - this._startedAt < 2500) return;
		this._probing = true;
		this._lastProbe = Date.now();
		try {
			const found = await C.probeDevices(this.link);
			for (const d of found) this.disc?.addProbed(d);
		} finally { this._probing = false; }
	}

	devices() { return this.disc ? this.disc.list() : []; }
	device(type) { return this.devices().find((d) => d.type === type) || null; }

	/** erkanntes Lenkrad (aus 0x401 bzw. Heartbeat-Varianten und STM32-DID) */
	wheel() {
		const v = this.live.clutch?.variant ?? this.disc?.variant ?? null;
		return wheelFor(v, this.stmVariant);
	}

	/** Dongle-Funkstatus aktuell? (0x222 kommt alle 500 ms) */
	dongleFresh() { return this.live.dongle && Date.now() - this.live.dongle.at < 2000; }
	wheelFresh() { return this.live.clutch && Date.now() - this.live.clutch.at < 3000; }
}
