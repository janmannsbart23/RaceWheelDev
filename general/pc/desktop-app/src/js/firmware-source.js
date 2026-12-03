/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * firmware-source.js – woher die Firmware kommt
 *
 *   online: das veröffentlichte Release des Web-Flashers (GitHub Pages, firmware/manifest.json)
 *   lokal:  ein Ordner mit manifest.json, z. B. C:\GIT\SelfbuildRaceWheel_Flasher oder der dist-Ordner
 *           von tools/release_sync – der Hauptprozess liefert ihn unter app://fw/ aus
 * Format des Manifests: general/pc/webflasher/README.md (products[].update / .install)
 */
import * as C from '../shared/js/core.js';

export const ONLINE_BASE = 'https://janmannsbart23.github.io/SelfbuildRaceWheel_Flasher/firmware/';
export const DEMO_BASE = 'demo';

export class FirmwareSource {
	constructor(store) {
		this.store = store;
		this.manifest = null;
		this.products = [];
		this.base = null;
		this.label = 'nicht geladen';
		this.error = null;
	}

	get mode() { return this.store.get('fwMode', 'online'); }

	async load() {
		this.error = null;
		const mode = this.mode;
		try {
			if (mode === 'local') {
				const dir = this.store.get('fwFolder');
				if (!dir) throw new Error('Kein Ordner gewählt');
				const r = await window.rwHost.setFirmwareFolder(dir);
				if (!r || r.error) throw new Error(r?.error || 'Ordner nicht gefunden');
				this.base = 'app://fw/';
				this.label = `Ordner ${r.path}`;
			} else {
				this.base = this.store.get('fwUrl') || ONLINE_BASE;
				this.label = 'Online-Release';
			}
			const res = await fetch(`${this.base}manifest.json`, { cache: 'no-cache' });
			if (!res.ok) throw new Error(`manifest.json: HTTP ${res.status}`);
			this.manifest = await res.json();
			this.products = this.manifest.products || [];
			if (this.manifest.generated) this.label += ` vom ${new Date(this.manifest.generated).toLocaleDateString('de-DE')}`;
		} catch (e) {
			this.manifest = null;
			this.products = [];
			this.error = e.message;
		}
		return this;
	}

	/** Demo: ein erfundenes Release, damit sich Updates ausprobieren lassen */
	loadDemo() {
		const p = (id, type, name, version, variant) => ({ id, type, name, version, variant, update: { file: `${id}.demo`, size: 24 * 1024 } });
		this.manifest = { name: 'Demo', udsKey: null };
		this.products = [
			p('wheel_esp-demo', 6, 'Wheel ESP32 (Demo)', '1.6.3', null),
			p('wheel_stm-demo', 5, 'Wheel STM32 (Demo)', '1.1.1', null),
			p('display-demo', 8, 'Display (Demo)', '2.3.1', null),
		];
		this.base = DEMO_BASE;
		this.label = 'Demo-Release';
		this.error = null;
	}

	async fetchFile(rel, sha) {
		if (this.base === DEMO_BASE) {
			// passendes Schein-Image: ESP beginnt mit 0xE9, STM32 als .bin ab 0x08008000
			const size = 24 * 1024;
			const u8 = new Uint8Array(size).map((_, i) => (i * 31) & 0xff);
			if (!rel.startsWith('wheel_stm')) { u8.fill(0, 0, 32); u8[0] = 0xe9; u8[12] = rel.startsWith('display') ? 18 : 9; }
			return u8;
		}
		const r = await fetch(`${this.base}${rel}`, { cache: 'no-cache' });
		if (!r.ok) throw new Error(`${rel}: HTTP ${r.status}`);
		const u8 = new Uint8Array(await r.arrayBuffer());
		if (sha && crypto.subtle) {
			const h = C.hex(new Uint8Array(await crypto.subtle.digest('SHA-256', u8)), '').toLowerCase();
			if (h !== sha) throw new Error(`${rel}: Prüfsumme passt nicht (Download beschädigt?)`);
		}
		return u8;
	}

	/** Dateiname für prepareUpdateImage (Demo: STM als .bin, ESP als .bin) */
	fileNameFor(prod) {
		if (this.base === DEMO_BASE) return prod.type === 5 ? 'demo.bin' : 'firmware.bin';
		return prod.update.file;
	}

	/** passende Update-Pakete für ein Gerät, das wahrscheinlichste zuerst (wie im Web-Flasher) */
	productsFor(dev, wheel, stmVariantDid) {
		let list = this.products.filter((p) => p.type === dev.type && p.update);
		const espVariant = wheel ? (wheel.variant === 5 ? 3 : wheel.variant) : dev.variant;
		if (dev.type === 5 && espVariant != null && list.some((p) => p.variant != null)) {
			const allowed = C.stmVariantsFor(espVariant);
			const v = list.filter((p) => allowed.includes(p.variant));
			if (v.length) {
				const pref = C.pickStmVariant(espVariant, C.stmVariantFromDid(espVariant, stmVariantDid), this.store.get('stmVariant'));
				list = [...v.filter((p) => p.variant === pref), ...v.filter((p) => p.variant !== pref)];
			}
		} else if (espVariant != null && list.some((p) => p.variant != null)) {
			const v = list.filter((p) => p.variant === espVariant);
			if (v.length) list = v;
		}
		if (dev.type === 8 && list.length > 1) {
			const rev = this.store.get('displayRev');
			if (rev != null) {
				const m = list.filter((p) => C.buildFits(p, 'ESP32-P4', rev)).sort((a, b) => (b.chipRev?.min ?? 0) - (a.chipRev?.min ?? 0));
				if (m.length) list = [m[0], ...list.filter((p) => p !== m[0])];
			}
		}
		return list;
	}
}
