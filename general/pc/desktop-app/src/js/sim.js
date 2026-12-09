/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * sim.js – simuliertes Lenkrad mit Dongle für den Demo-Modus (und die Tests)
 *
 * Spricht SLCAN wie der echte Dongle (z/Z-Quittung) und simuliert:
 *   Dongle (0x222/0x223), Lenkrad-ESP (Heartbeat, 0x400/0x401), STM32 und Display (Heartbeat),
 *   je einen UDS-Server mit DID-Verzeichnis, Einstellungs-DIDs (docs/settings-dids.md),
 *   SecurityAccess, 0x2C/0x2A (periodische Frames auf Antwort-ID + 0x40) und Firmware-Update.
 * Der Demo-Schlüssel ist 00 01 02 … 0F.
 */
import * as C from '../shared/js/core.js';

const enc = new TextEncoder();

/** Verzögerte Zustellung in fester Reihenfolge (Funk vertauscht keine Frames) */
function fifo() {
	const q = [];
	let timer = null;
	const pump = () => {
		timer = null;
		const now = Date.now();
		while (q.length && q[0].at <= now) q.shift().fn();
		if (q.length) timer = setTimeout(pump, Math.max(1, q[0].at - now));
	};
	return {
		push(delayMs, fn) {
			const at = Math.max(q.length ? q[q.length - 1].at : 0, Date.now() + Math.round(delayMs));
			q.push({ at, fn });
			if (!timer) timer = setTimeout(pump, Math.max(1, at - Date.now()));
		},
		clear() { q.length = 0; if (timer) clearTimeout(timer); timer = null; },
	};
}

const DEMO_KEY = Uint8Array.from({ length: 16 }, (_, i) => i);

// Typen wie CUdsDidRegistry: 0 bool, 1 u8, 3 u16, 5 u32
const T = { bool: 0, u8: 1, u16: 3, u32: 5 };
const SZ = { 0: 1, 1: 1, 3: 2, 5: 4 };
const RO = 0x01, RW = 0x03;

function le(type, v) {
	const u8 = new Uint8Array(SZ[type]);
	const dv = new DataView(u8.buffer);
	if (type === T.u16) dv.setUint16(0, v, true);
	else if (type === T.u32) dv.setUint32(0, v >>> 0, true);
	else u8[0] = type === T.bool ? (v ? 1 : 0) : v;
	return u8;
}
function fromLe(type, u8) {
	const dv = new DataView(u8.buffer, u8.byteOffset, u8.byteLength);
	if (type === T.u16) return dv.getUint16(0, true);
	if (type === T.u32) return dv.getUint32(0, true);
	return type === T.bool ? u8[0] !== 0 : u8[0];
}

class SimNode {
	constructor(bus, { type, nr = 1, version, dids }) {
		this.bus = bus;
		this.type = type; this.nr = nr;
		this.version = version;
		this.inBoot = false;
		this.dids = dids;                      // [{did, name, type, access, get, set}]
		this.byDid = new Map(dids.map((d) => [d.did, d]));
		this.session = 1;
		this.unlocked = false;
		this.seed = null;
		this.dyn = new Map();                  // F2xx -> [{did,pos,size}]
		this.periodic = new Map();             // pdid -> {period, next}
		this.lastReq = Date.now();
		this.reqId = C.udsRequestId(type, nr);
		this.tp = new C.IsoTp(bus.devLink, this.reqId + C.RX_OFFSET, this.reqId, { timeoutMs: 3000 });   // sendet Antworten, empfängt Anfragen
		this.dl = null;
		this._run();
	}

	heartbeat() {
		const [a, b, c] = this.version.split('.').map(Number);
		this.bus.toPc({ id: (C.HB_BASE | (this.type << 8) | this.nr) >>> 0, ext: true,
			data: Uint8Array.of(0, this.inBoot ? 0x10 : 0, this.type, this.nr, a, b, c, 2) });
	}

	_value(d) { return le(d.type, d.get()); }

	_dynValue(list) {
		const out = [];
		for (const s of list) out.push(...this._value(this.byDid.get(s.did)).subarray(s.pos - 1, s.pos - 1 + s.size));
		return Uint8Array.from(out);
	}

	cyclic(now) {
		if (now - this.lastReq > 5000 && (this.periodic.size || this.dyn.size)) {
			this.periodic.clear(); this.dyn.clear();
		}
		if (this.session === 3 && now - this.lastReq > 5000) { this.session = 1; this.unlocked = false; }
		for (const [pdid, p] of this.periodic) {
			if (now < p.next) continue;
			p.next += p.period;
			if (now - p.next > p.period) p.next = now + p.period;
			const list = this.dyn.get(0xf200 | pdid);
			if (!list) { this.periodic.delete(pdid); continue; }
			this.bus.toPc({ id: (this.reqId + 0x80) >>> 0, ext: true, data: Uint8Array.of(pdid, ...this._dynValue(list)) });
		}
	}

	async _run() {
		for (;;) {
			const req = await this.tp.receive(1e9);
			if (this.bus.closed) return;
			if (!req) continue;
			this.lastReq = Date.now();
			let rsp;
			try { rsp = await this.handle(req); } catch (e) { rsp = [0x7f, req[0], 0x22]; }
			if (rsp) { try { await this.tp.send(Uint8Array.from(rsp)); } catch (e) { /* Tester weg (keine FlowControl) */ } }
		}
	}

	async handle(r) {
		const sid = r[0];
		const neg = (nrc) => [0x7f, sid, nrc];
		await C.sleep(this.bus.latency());
		switch (sid) {
			case 0x3e: return [0x7e, 0x00];
			case 0x10:
				if (r[1] === 0x02) {
					if (!this.inBoot) {
						// App startet in den UDS-Bootloader neu: danach gesperrt, Programming-Session
						this.inBoot = true; this.session = 2; this.unlocked = false;
						await C.sleep(300);
						this.heartbeat();
						return [0x50, 0x02, 0, 0x32, 0x01, 0xf4];
					}
				}
				this.session = r[1];
				if (r[1] === 1) this.unlocked = false;
				return [0x50, r[1], 0, 0x32, 0x01, 0xf4];
			case 0x11:
				setTimeout(() => {
					if (this.dl?.done) { this.version = this.dl.newVersion; }
					this.inBoot = false; this.session = 1; this.unlocked = false; this.dl = null;
					this.heartbeat();
				}, 900);
				return [0x51, 0x01];
			case 0x27:
				if (r[1] === 0x01) {
					if (this.unlocked) return [0x67, 0x01, ...new Uint8Array(16)];
					this.seed = Uint8Array.from({ length: 16 }, () => (Math.random() * 256) | 0);
					return [0x67, 0x01, ...this.seed];
				}
				if (r[1] === 0x02) {
					if (!this.seed) return neg(0x24);
					const want = C.aesCmac(DEMO_KEY, this.seed);
					this.seed = null;
					if (C.hex(want) !== C.hex(r.subarray(2))) return neg(0x35);
					this.unlocked = true;
					return [0x67, 0x02];
				}
				return neg(0x12);
			case 0x22: return this._read(r);
			case 0x2e: {
				if (this.inBoot) return neg(0x11);
				const did = (r[1] << 8) | r[2];
				const d = this.byDid.get(did);
				if (!d) return neg(0x31);
				if (!(d.access & 0x02)) return neg(0x31);
				if (!(d.access & 0x04) && !this.unlocked) return neg(0x33);
				const data = r.subarray(3);
				if (data.length !== SZ[d.type]) return neg(0x13);
				const ok = d.set(fromLe(d.type, data));
				if (ok === false) return neg(0x31);
				return [0x6e, r[1], r[2]];
			}
			case 0x2c: {
				if (this.inBoot) return neg(0x11);
				if (r[1] === 0x03) {
					if (r.length === 2) { this.dyn.clear(); this.periodic.clear(); return [0x6c, 0x03]; }
					const did = (r[2] << 8) | r[3];
					this.dyn.delete(did); this.periodic.delete(did & 0xff);
					return [0x6c, 0x03, r[2], r[3]];
				}
				if (r[1] !== 0x01) return neg(0x12);
				if (r.length < 8 || (r.length - 4) % 4) return neg(0x13);
				const did = (r[2] << 8) | r[3];
				const list = [...(this.dyn.get(did) || [])];
				for (let p = 4; p < r.length; p += 4) {
					const src = (r[p] << 8) | r[p + 1], d = this.byDid.get(src);
					if (!d || r[p + 2] < 1 || r[p + 2] - 1 + r[p + 3] > SZ[d.type]) return neg(0x31);
					list.push({ did: src, pos: r[p + 2], size: r[p + 3] });
				}
				this.dyn.set(did, list);
				return [0x6c, 0x01, r[2], r[3]];
			}
			case 0x2a: {
				if (this.inBoot) return neg(0x11);
				const mode = r[1];
				if (mode === 0x04) {
					if (r.length === 2) this.periodic.clear();
					for (const p of r.subarray(2)) this.periodic.delete(p);
					return [0x6a];
				}
				const period = { 1: 1000, 2: 200, 3: 50 }[mode];
				if (!period) return neg(0x31);
				for (const p of r.subarray(2)) {
					const list = this.dyn.get(0xf200 | p);
					if (!list || this._dynValue(list).length > 7) return neg(0x31);
				}
				for (const p of r.subarray(2)) this.periodic.set(p, { period, next: Date.now() });
				return [0x6a];
			}
			case 0x19: return [0x59, 0x02, 0xff, ...(this.dtcs || []).flatMap((d) => [d.code >> 16, (d.code >> 8) & 0xff, d.code & 0xff, d.status])];
			case 0x14: this.dtcs = []; return [0x54];
			case 0x31: return [0x71, r[1], r[2], r[3], 0x00];   // Prüfung / Löschen: ok
			case 0x34: {
				if (!this.inBoot || !this.unlocked) return neg(0x33);
				this.dl = { expected: 1, received: 0, done: false };
				return [0x74, 0x20, 0x01, 0x02];               // 258 = 256 Daten + SID + Zähler
			}
			case 0x36: {
				if (!this.dl) return neg(0x24);
				if (r[1] === ((this.dl.expected - 1) & 0xff)) return [0x76, r[1]];   // Wiederholung
				if (r[1] !== (this.dl.expected & 0xff)) return neg(0x73);
				this.dl.expected++;
				this.dl.received += r.length - 2;
				return [0x76, r[1]];
			}
			case 0x37: {
				if (!this.dl) return neg(0x24);
				this.dl.done = true;
				const [a, b, c] = this.version.split('.').map(Number);
				this.dl.newVersion = `${a}.${b}.${c + 1}`;
				return [0x77];
			}
			default: return neg(0x11);
		}
	}

	_read(r) {
		const out = [0x62];
		for (let p = 1; p + 1 < r.length; p += 2) {
			const did = (r[p] << 8) | r[p + 1];
			if (did === 0xfd00) { out.push(0xfd, 0x00, this.dids.length >> 8, this.dids.length & 0xff, 1); continue; }
			if (did > 0xfd00 && did <= 0xfd00 + this.dids.length) {
				const d = this.dids[did - 0xfd01];
				const name = enc.encode(d.name);
				out.push(did >> 8, did & 0xff, d.did >> 8, d.did & 0xff, d.type, d.access, name.length, ...name);
				continue;
			}
			if (this.dyn.has(did)) { out.push(did >> 8, did & 0xff, ...this._dynValue(this.dyn.get(did))); continue; }
			const d = this.byDid.get(did);
			if (d && !this.inBoot) out.push(did >> 8, did & 0xff, ...this._value(d));
		}
		return out.length === 1 ? [0x7f, 0x22, 0x31] : out;
	}
}

/** Ein simuliertes Rad. wheel: Variante 1..5 (catalog.WHEELS) */
export function createSimulator({ wheel = 5, loss = 0.002 } = {}) {
	const espVariant = wheel === 5 ? 3 : wheel;
	const hasStm = wheel !== 4;
	const hasDisplay = wheel >= 3;
	const analog = wheel === 5;

	let onData = null;
	const devListeners = new Set();
	const toPcQ = fifo(), toDevQ = fifo();
	const bus = {
		closed: false,
		latency: () => 8 + Math.random() * 12,
		toPc(f) {
			if (bus.closed || !onData) return;
			if (Math.random() < loss) return;   // gelegentlich ein verlorener Funk-Frame
			toPcQ.push(3 + Math.random() * 4, () => onData && onData(enc.encode(C.encodeSlcan(f))));
		},
		devLink: {
			addListener: (fn) => { devListeners.add(fn); return () => devListeners.delete(fn); },
			send: async (f) => { bus.toPc(f); return { ack: Promise.resolve(true) }; },
		},
	};

	// ---------------------------------------------------------------- Zustand des Rads
	// Standardfarben der BasicGT3-Tasten wie SideLeds.cpp (DEFAULT_COLORS)
	const LED_DEFAULTS = { 0x1110: 0x0000ff, 0x1112: 0x00ff00, 0x1114: 0x550000, 0x1115: 0x000055, 0x1116: 0x005500,
		0x1117: 0x00554a, 0x1119: 0x005500, 0x111a: 0x000055, 0x111b: 0x550000, 0x111c: 0x554a00 };
	const st = {
		bite: 42, ledIntro: 1, ledMax: 1500, page: 2,
		cl: { lr: 410, lp: 3620, rr: 380, rp: 3710, dz: 3 },
		disp: { lap: 1, fuel: 2, invalid: true, pos: true, tyre: 110, brake: 700, flags: true, link: true, banner: 3, bright: 80, gearView: 0, tyreView: 0, shiftCue: 0 },
		radio: { rx: 18233, lost: 41, tx: 9412, fail: 3, retry: 57, full: 0, dup: 12, q: 0, canFail: 0, busoff: 0, restarts: 0, state: 0 },
		buttons: 0n, rawL: 0, rawR: 0,
		leds: { ram: { ...LED_DEFAULTS }, flash: { ...LED_DEFAULTS } },
	};
	const set = (o, k, min, max) => (v) => { if (v < min || v > max) return false; o[k] = v; return true; };

	const common = (fw) => [
		{ did: 0x0002, name: 'fw_version', type: T.u32, access: RO, get: () => fw() },
		{ did: 0x000f, name: 'boot_count', type: T.u32, access: RO, get: () => 117 },
		{ did: 0x0017, name: 'lib_version', type: T.u32, access: RO, get: () => 0x020500 },
	];
	const nodes = [];
	const verNum = (n) => () => { const [a, b, c] = n.version.split('.').map(Number); return (a << 16) | (b << 8) | c; };


	// LED-Farben im Lenkrad-ESP ab 1.8.0 (wie WheelLedMap.hpp / WheelLedColors): Tasten je LED, sonst je Segment
	const ESP_LED_SEGMENTS = {
		1: [['leftButtonsTop', 'b', 3], ['leftThumbEncoder', 'e', 3, 0x0000ff], ['leftButtonsBot', 'b', 1], ['rightButtonsBot', 'b', 1],
			['rightThumbEncoder', 'e', 3, 0x00ff00], ['rightButtonsTop', 'b', 3]],
		2: [['leftThumbEncoder', 'e', 3, 0x0000ff], ['leftButtonsTop', 'b', 5], ['leftSideEncoder', 'e', 2, 0xffffff], ['leftJoystick', 'j', 8],
			['rightJoystick', 'j', 8], ['rightSideEncoder', 'e', 2, 0xffffff], ['rightButtonsTop', 'b', 5], ['rightThumbEncoder', 'e', 3, 0x00ff00]],
		3: [['leftThumbEncoder', 'e', 3, 0x0000ff], ['leftButtonsTop', 'b', 3], ['leftSideEncoder', 'e', 3, 0xffffff], ['leftButtonsBot', 'b', 2],
			['leftTitle', 't', 3], ['middleTitle', 't', 3], ['rightTitle', 't', 3], ['rightButtonsBot', 'b', 2], ['rightSideEncoder', 'e', 3, 0xffffff],
			['rightButtonsTop', 'b', 3], ['rightThumbEncoder', 'e', 3, 0x00ff00]],
	};
	const espLedSlots = [];
	for (const [seg, kind, count, def = 0] of ESP_LED_SEGMENTS[wheel === 5 ? 3 : wheel] || []) {
		if (kind === 'b') for (let k = 1; k <= count; k++) espLedSlots.push({ name: `led_${seg}_${k}`, def });
		else espLedSlots.push({ name: `led_${seg}`, def });
	}
	const espLedDefaults = () => ({ override: 0, colors: espLedSlots.map((x) => x.def) });
	st.espLeds = { ram: espLedDefaults(), flash: null };   // flash null = nichts gespeichert (Standard)
	const espLedSaved = () => st.espLeds.flash || espLedDefaults();
	const esp = { type: 6, version: '1.8.0', dids: null };
	esp.dids = () => [
		...common(verNum(espNode)),
		{ did: 0x1001, name: 'bitepoint', type: T.u8, access: RO, get: () => st.bite },
		...[['radio_rx', 'rx'], ['radio_lost', 'lost'], ['radio_tx', 'tx'], ['radio_tx_fail', 'fail'], ['radio_retry', 'retry'],
			['radio_full', 'full'], ['radio_dup', 'dup'], ['radio_can_q_full', 'q'], ['can_tx_fail', 'canFail'], ['can_busoff', 'busoff'],
			['can_restarts', 'restarts'], ['can_state', 'state']].map(([n, k], i) =>
			({ did: 0x0120 + i, name: n, type: k === 'state' ? T.u8 : T.u32, access: RO, get: () => st.radio[k] })),
		{ did: 0x2000, name: 'set_bitepoint', type: T.u8, access: RW, get: () => st.bite, set: set(st, 'bite', 0, 100) },
		{ did: 0x2001, name: 'set_led_intro', type: T.u8, access: RW, get: () => st.ledIntro, set: (v) => { if (![0, 1, 2, 3, 9].includes(v)) return false; st.ledIntro = v; return true; } },
		{ did: 0x2002, name: 'set_led_max_ma', type: T.u16, access: RW, get: () => st.ledMax, set: (v) => { if (v && (v < 500 || v > 3000)) return false; st.ledMax = v; return true; } },
		...(hasDisplay ? [{ did: 0x2003, name: 'set_page', type: T.u8, access: RW, get: () => st.page, set: set(st, 'page', 0, 8) }] : []),
		...(espLedSlots.length ? [
			{ did: 0x2030, name: 'set_led_override', type: T.u8, access: RW, get: () => st.espLeds.ram.override,
				set: (v) => { if (v > 1) return false; st.espLeds.ram.override = v; return true; } },
			{ did: 0x2031, name: 'led_colors_save', type: T.u8, access: RW,
				get: () => (JSON.stringify(st.espLeds.ram) !== JSON.stringify(espLedSaved()) ? 1 : 0),
				set: (v) => {
					if (v === 1) st.espLeds.flash = structuredClone(st.espLeds.ram);
					else if (v === 2) st.espLeds.ram = structuredClone(espLedSaved());
					else if (v === 3) st.espLeds.ram = espLedDefaults();
					else return false;
					return true;
				} },
			...espLedSlots.map((x, n) => ({ did: 0x2040 + n, name: x.name, type: T.u32, access: RW, get: () => st.espLeds.ram.colors[n],
				set: (v) => { if (v > 0xffffff) return false; st.espLeds.ram.colors[n] = v; return true; } })),
		] : []),
	];
	const espNode = new SimNode(bus, { type: 6, version: esp.version, dids: [] });
	espNode.dids = esp.dids(); espNode.byDid = new Map(espNode.dids.map((d) => [d.did, d]));
	nodes.push(espNode);

	if (hasStm) {
		const n = new SimNode(bus, { type: 5, version: '1.1.0', dids: [] });
		n.dids = [
			...common(verNum(n)),
			{ did: 0x0100, name: 'wheel_variant', type: T.u8, access: RO, get: () => wheel },
			...(analog ? [
				{ did: 0x2010, name: 'cl_left_rel', type: T.u16, access: RW, get: () => st.cl.lr, set: set(st.cl, 'lr', 0, 4095) },
				{ did: 0x2011, name: 'cl_left_pull', type: T.u16, access: RW, get: () => st.cl.lp, set: set(st.cl, 'lp', 0, 4095) },
				{ did: 0x2012, name: 'cl_right_rel', type: T.u16, access: RW, get: () => st.cl.rr, set: set(st.cl, 'rr', 0, 4095) },
				{ did: 0x2013, name: 'cl_right_pull', type: T.u16, access: RW, get: () => st.cl.rp, set: set(st.cl, 'rp', 0, 4095) },
				{ did: 0x2014, name: 'cl_deadzone', type: T.u8, access: RW, get: () => st.cl.dz, set: set(st.cl, 'dz', 0, 20) },
				{ did: 0x2015, name: 'cl_reset_auto', type: T.bool, access: RW, get: () => false, set: () => { Object.assign(st.cl, { lr: 0, lp: 0, rr: 0, rp: 0 }); return true; } },
				{ did: 0x2018, name: 'cl_raw_left', type: T.u16, access: RO, get: () => st.rawL },
				{ did: 0x2019, name: 'cl_raw_right', type: T.u16, access: RO, get: () => st.rawR },
			] : []),
			...(wheel === 1 ? [
				...[[0x1110, 'led_enc_thumb_l'], [0x1112, 'led_enc_thumb_r'], [0x1114, 'led_btn_l_top_0'], [0x1115, 'led_btn_l_top_1'],
					[0x1116, 'led_btn_l_top_2'], [0x1117, 'led_btn_l_bot_0'], [0x1119, 'led_btn_r_top_0'], [0x111a, 'led_btn_r_top_1'],
					[0x111b, 'led_btn_r_top_2'], [0x111c, 'led_btn_r_bot_0']].map(([did, name]) =>
					({ did, name, type: T.u32, access: RW, get: () => st.leds.ram[did] ?? 0, set: (v) => { if (v > 0xffffff) return false; st.leds.ram[did] = v; return true; } })),
				{ did: 0x111f, name: 'led_colors_save', type: T.u8, access: RW,
					get: () => (JSON.stringify(st.leds.ram) !== JSON.stringify(st.leds.flash) ? 1 : 0),
					set: (v) => {
						if (v === 1) st.leds.flash = { ...st.leds.ram };
						else if (v === 2) st.leds.ram = { ...st.leds.flash };
						else if (v === 3) st.leds.ram = { ...LED_DEFAULTS };
						else return false;
						return true;
					} },
			] : []),
		];
		n.byDid = new Map(n.dids.map((d) => [d.did, d]));
		n.dtcs = [{ code: 0x010203, status: 0x08 }];
		nodes.push(n);
	}
	if (hasDisplay) {
		const n = new SimNode(bus, { type: 8, version: '2.3.0', dids: [] });
		const D = st.disp;
		n.dids = [
			...common(verNum(n)),
			{ did: 0x2020, name: 'n_lap', type: T.u8, access: RW, get: () => D.lap, set: set(D, 'lap', 0, 2) },
			{ did: 0x2021, name: 'n_fuel', type: T.u8, access: RW, get: () => D.fuel, set: set(D, 'fuel', 0, 5) },
			{ did: 0x2022, name: 'n_invalid', type: T.bool, access: RW, get: () => D.invalid, set: (v) => { D.invalid = v; } },
			{ did: 0x2023, name: 'n_position', type: T.bool, access: RW, get: () => D.pos, set: (v) => { D.pos = v; } },
			{ did: 0x2024, name: 'n_tyre_hot', type: T.u8, access: RW, get: () => D.tyre, set: (v) => { if (v && (v < 90 || v > 130)) return false; D.tyre = v; } },
			{ did: 0x2025, name: 'n_brake_hot', type: T.u16, access: RW, get: () => D.brake, set: (v) => { if (v && (v < 400 || v > 1000)) return false; D.brake = v; } },
			{ did: 0x2026, name: 'n_flags', type: T.bool, access: RW, get: () => D.flags, set: (v) => { D.flags = v; } },
			{ did: 0x2027, name: 'n_link', type: T.bool, access: RW, get: () => D.link, set: (v) => { D.link = v; } },
			{ did: 0x2028, name: 'banner_s', type: T.u8, access: RW, get: () => D.banner, set: set(D, 'banner', 2, 6) },
			{ did: 0x2029, name: 'brightness', type: T.u8, access: RW, get: () => D.bright, set: set(D, 'bright', 10, 100) },
			{ did: 0x202A, name: 'race_gear_view', type: T.u8, access: RW, get: () => D.gearView, set: set(D, 'gearView', 0, 1) },
			{ did: 0x202B, name: 'race_tyre_view', type: T.u8, access: RW, get: () => D.tyreView, set: set(D, 'tyreView', 0, 2) },
			{ did: 0x202C, name: 'shift_cue', type: T.u8, access: RW, get: () => D.shiftCue, set: set(D, 'shiftCue', 0, 2) },
		];
		n.byDid = new Map(n.dids.map((d) => [d.did, d]));
		nodes.push(n);
	}

	// ---------------------------------------------------------------- PC -> Gerät
	const fromPc = (line) => {
		const c = line[0];
		if (c === 'C' || c === 'S' || c === 'O' || line === '') return '\r';
		const f = C.decodeSlcan(line);
		if (!f) return '\x07';
		toDevQ.push(3 + Math.random() * 5, () => {
			if (bus.closed || Math.random() < loss) return;   // gelegentlich verloren
			for (const fn of devListeners) fn(f);
		});
		return 'Z\r';
	};
	let line = '';
	const stream = {
		write: async (u8) => {
			for (const b of u8) {
				if (b === 0x0d) {
					const resp = fromPc(line);
					line = '';
					if (resp && onData) { const r = enc.encode(resp); toPcQ.push(1, () => onData && onData(r)); }
				} else line += String.fromCharCode(b);
			}
		},
		onData: (cb) => { onData = cb; },
	};

	// ---------------------------------------------------------------- Takt
	const t0 = Date.now();
	const timers = [];
	timers.push(setInterval(() => { for (const n of nodes) n.heartbeat(); }, 1000));
	timers.push(setInterval(() => {
		bus.toPc({ id: 0x222, ext: false, data: Uint8Array.of(0x07, 0x24, 0x6f, 0x28, 0x9a, 0x11, 0x3c, 0) });
		bus.toPc({ id: 0x223, ext: false, data: Uint8Array.of(0x24, 0x6f, 0x28, 0x10, 0x20, 0x30, 1, 4) });
	}, 500));
	timers.push(setInterval(() => {
		const t = (Date.now() - t0) / 1000;
		// Tastenlauf: eine Taste nach der anderen, Encoder-Pulse zwischendurch
		const k = Math.floor(t * 3) % 40;
		st.buttons = (1n << BigInt(k)) | (Math.floor(t * 7) % 9 === 0 ? 1n << 33n : 0n);
		const l = Math.max(0, Math.sin(t * 0.9)), r = Math.max(0, Math.sin(t * 0.9 + 2));
		st.rawL = Math.round(st.cl.lr + (st.cl.lp - st.cl.lr || 3200) * l);
		st.rawR = Math.round(st.cl.rr + (st.cl.rp - st.cl.rr || 3300) * r);
		const lp = Math.round(l * 100), rp = Math.round(r * 100);
		const espN = nodes[0];
		if (espN.inBoot) return;
		const b = new Uint8Array(8);
		for (let i = 0; i < 8; i++) b[i] = Number((st.buttons >> BigInt(8 * i)) & 0xffn);
		bus.toPc({ id: 0x400, ext: false, data: b });
		const [a, bb, c] = espN.version.split('.').map(Number);
		bus.toPc({ id: 0x401, ext: false, data: Uint8Array.of(analog ? lp : 0, analog ? rp : 0, Math.max(lp, rp), st.bite, espVariant, a, bb, c) });
		st.radio.rx += 5; st.radio.tx += 3;
	}, 50));
	timers.push(setInterval(() => { const now = Date.now(); for (const n of nodes) n.cyclic(now); }, 10));
	setTimeout(() => { for (const n of nodes) n.heartbeat(); }, 200);

	return {
		stream,
		key: DEMO_KEY,
		state: st,
		bus,
		nodes,
		close() {
			bus.closed = true;
			onData = null;
			toPcQ.clear(); toDevQ.clear();
			for (const t of timers) clearInterval(t);
			for (const n of nodes) n.tp.close?.();
		},
	};
}
