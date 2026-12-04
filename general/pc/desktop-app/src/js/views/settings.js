/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * Einstellungen – die Konfigurationsseiten des AdvancedDisplayWheel (SETTINGS, CLUTCH SETUP) als
 * Desktop-Seite, für alle Lenkräder. Werte liegen in den Geräten (UDS-DIDs, siehe catalog.js und
 * docs/settings-dids.md); was ein Gerät nicht anbietet, steht ausgegraut mit Hinweis da.
 * Dazu: Kupplungs-Kalibrierung (analoge Wippen) und LED-Farben (Lenkrad-ESP ab 1.8.0, alte BasicGT3-Bestückung im STM32).
 */
import { el, toast, confirmBox } from '../ui.js';
import { DEV, DEVICE_NAMES, SETTINGS, SETTING_GROUPS, CLUTCH_LIVE, CLUTCH_RESET_DID, LED_ESP, LED_STM, LED_KINDS, ledLabel } from '../catalog.js';

export function render(ctx) {
	const { conn } = ctx;
	const node = el('div');
	let loaded = null;          // { wheel, devs: Map type -> {dev, dir}, values: Map key -> value, avail: Map key -> reason|null }
	const pending = new Map();  // key -> neuer Wert
	const rowState = new Map(); // key -> {text, kind}
	let loading = false;
	let disposed = false;
	let wizard = null;
	let leds = null;            // { dev, source, slots, colors: Map did -> '#rrggbb', override, unsaved, busy, error }

	async function load() {
		if (loading || !conn.connected) return;
		loading = true;
		draw();
		const wheel = conn.wheel();
		const list = SETTINGS.filter((s) => s.when(wheel));
		const devs = new Map();
		const values = new Map();
		const avail = new Map();
		for (const type of [...new Set(list.map((s) => s.dev))]) {
			const dev = conn.device(type);
			if (!dev || dev.bootloader) { devs.set(type, { dev: null }); continue; }
			const dir = await conn.uds.directory(dev);
			devs.set(type, { dev, dir });
			const entries = [];
			for (const s of list.filter((x) => x.dev === type)) {
				const e = dir.byDid.get(s.did);
				if (!e) {
					avail.set(s.key, dir.unsupported ? 'Gerät antwortet nicht auf das DID-Verzeichnis'
						: dir.incomplete ? 'Verzeichnis unvollständig (Funk) – neu laden' : 'braucht neuere Firmware');
					continue;
				}
				if (!(e.access & 0x02)) { avail.set(s.key, 'nur lesbar'); }
				entries.push({ did: s.did, type: e.type, key: s.key });
			}
			try {
				const v = await conn.uds.read(dev, entries);
				for (const e of entries) if (v.has(e.did)) values.set(e.key, v.get(e.did));
			} catch (e) {
				for (const x of entries) avail.set(x.key, `Lesen fehlgeschlagen: ${e.message}`);
			}
		}
		for (const s of list) if (!devs.get(s.dev)?.dev) avail.set(s.key, `${DEVICE_NAMES[s.dev]} nicht erreichbar`);
		leds = wheel?.ledSlots ? await loadLeds() : null;
		loaded = { wheel, devs, values, avail, list };
		pending.clear();
		rowState.clear();
		loading = false;
		if (!disposed) draw();
	}

	async function save() {
		const items = [...pending.entries()];
		for (const [key, value] of items) {
			const s = SETTINGS.find((x) => x.key === key);
			const { dev, dir } = loaded.devs.get(s.dev);
			const e = dir.byDid.get(s.did);
			rowState.set(key, { text: 'speichere …' });
			draw();
			try {
				await conn.uds.write(dev, s.did, e.type, value);
				loaded.values.set(key, value);
				pending.delete(key);
				rowState.set(key, { text: 'gespeichert', kind: 'ok' });
			} catch (err) {
				rowState.set(key, { text: err.message.replace(/ on 0x2E$/, ''), kind: 'err' });
			}
			draw();
		}
		const failed = items.filter(([k]) => pending.has(k)).length;
		if (failed) toast(`${failed} Einstellung(en) nicht gespeichert`, 'err'); else if (items.length) toast('Gespeichert', 'ok');
	}

	// ---------------------------------------------------------------- Bedienelemente
	function control(s) {
		const cur = pending.has(s.key) ? pending.get(s.key) : loaded.values.get(s.key);
		const disabled = !!loaded.avail.get(s.key);
		const set = (v) => {
			if (v === loaded.values.get(s.key)) pending.delete(s.key); else pending.set(s.key, v);
			rowState.delete(s.key);
			draw();
		};
		const fmt = (v) => (v == null ? '–' : `${v}${s.unit ? ` ${s.unit}` : ''}`);
		switch (s.control) {
			case 'toggle':
				return [el('input', { type: 'checkbox', checked: !!cur, disabled, onchange: (e) => set(e.target.checked) }), el('span', { class: 'val' }, cur == null ? '–' : cur ? 'an' : 'aus')];
			case 'select':
				return [el('select', { disabled, onchange: (e) => set(Number(e.target.value)) },
					cur == null ? el('option', {}, '–') : null,
					s.options.map(([v, l]) => el('option', { value: v, selected: cur === v }, l)))];
			case 'slider': {
				const val = el('span', { class: 'val' }, fmt(cur));
				return [el('input', {
					type: 'range', min: s.min, max: s.max, step: s.step || 1, value: cur ?? s.min, disabled,
					oninput: (e) => { val.textContent = fmt(Number(e.target.value)); },
					onchange: (e) => set(Number(e.target.value)),
				}), val];
			}
			case 'offOrRange': {
				const on = cur != null && cur !== 0;
				const val = el('span', { class: 'val' }, on ? fmt(cur) : s.offLabel);
				return [
					el('input', { type: 'checkbox', checked: on, disabled, title: 'an/aus', onchange: (e) => set(e.target.checked ? (loaded.values.get(s.key) || s.min) : 0) }),
					el('input', {
						type: 'range', min: s.min, max: s.max, step: s.step || 1, value: on ? cur : s.min, disabled: disabled || !on,
						oninput: (e) => { val.textContent = fmt(Number(e.target.value)); },
						onchange: (e) => set(Number(e.target.value)),
					}), val];
			}
			default:
				return [el('input', { type: 'number', min: s.min, max: s.max, value: cur ?? '', disabled, style: { width: '110px' },
					onchange: (e) => { const v = Math.max(s.min, Math.min(s.max, Number(e.target.value))); set(v); } }), el('span', { class: 'muted small' }, s.unit || '')];
		}
	}

	function row(s) {
		const reason = loaded.avail.get(s.key);
		const st = rowState.get(s.key);
		return el('div', { class: `set-row${pending.has(s.key) ? ' dirty' : ''}${reason ? ' unavailable' : ''}` },
			el('div', {}, el('b', {}, s.label), s.help ? el('div', { class: 'help' }, s.help) : null),
			el('div', { class: 'ctl' }, control(s)),
			el('div', { class: `state ${st?.kind === 'ok' ? 'chip ok' : st?.kind === 'err' ? 'chip err' : 'muted'}` },
				st ? st.text : reason ? reason : pending.has(s.key) ? 'geändert' : ''));
	}

	// ---------------------------------------------------------------- Kupplungs-Kalibrierung
	function clutchWizard() {
		const stm = loaded.devs.get(DEV.STM)?.dev;
		const hasRaw = stm && loaded.devs.get(DEV.STM).dir.byDid.has(CLUTCH_LIVE.rawLeft);
		const box = el('div', { class: 'card' });
		if (!hasRaw) {
			box.append(el('h2', {}, 'Kalibrierung'), el('div', { class: 'note' }, 'Die STM32-Firmware bietet die Rohwerte (DID 0x2018/0x2019) noch nicht an. Kalibrieren geht so lange am Display (CLUTCH SETUP).'));
			return box;
		}
		const steps = ['Loslassen', 'Links ziehen', 'Rechts ziehen', 'Speichern'];
		const W = wizard || { step: -1, rel: null, left: null, right: null, live: { l: 0, r: 0 }, mins: {}, maxs: {} };
		wizard = W;
		const stepBar = el('div', { class: 'wizard-steps' }, steps.map((t, i) => el('span', { class: i === W.step ? 'cur' : i < W.step ? 'done' : '' }, `${i + 1}. ${t}`)));
		const liveL = el('b', { class: 'mono' }, W.live.l), liveR = el('b', { class: 'mono' }, W.live.r);
		W.onLive = () => { liveL.textContent = W.live.l; liveR.textContent = W.live.r; };
		const text = [
			'Beide Wippen ganz loslassen, dann „Übernehmen“.',
			'Linke Wippe ganz ziehen und halten, dann „Übernehmen“.',
			'Rechte Wippe ganz ziehen und halten, dann „Übernehmen“.',
			'Werte prüfen und ins Lenkrad schreiben.',
		];
		const take = async () => {
			if (W.step === 0) W.rel = { l: W.live.l, r: W.live.r };
			if (W.step === 1) W.left = W.live.l;
			if (W.step === 2) W.right = W.live.r;
			if (W.step === 3) {
				const vals = { clLeftRel: W.rel.l, clLeftPull: W.left, clRightRel: W.rel.r, clRightPull: W.right };
				if (Math.abs(W.left - W.rel.l) < 300 || Math.abs(W.right - W.rel.r) < 300) {
					toast('Weg zu kurz (< 300 Schritte) – Wippen wirklich ganz gezogen?', 'err');
					return;
				}
				for (const [k, v] of Object.entries(vals)) pending.set(k, v);
				await save();
				stopWizard();
				return;
			}
			W.step++;
			draw();
		};
		const summary = W.step >= 3 ? el('dl', { class: 'kv', style: { marginTop: '10px' } },
			el('dt', {}, 'Links'), el('dd', { class: 'mono' }, `${W.rel.l} → ${W.left}`),
			el('dt', {}, 'Rechts'), el('dd', { class: 'mono' }, `${W.rel.r} → ${W.right}`)) : null;
		box.append(
			el('div', { class: 'row' }, el('h2', { class: 'grow' }, 'Kalibrierung'),
				el('button', { class: 'small danger', onclick: resetAuto }, 'Zurück auf Automatik')),
			el('p', { class: 'sub' }, 'Wie CLUTCH SETUP am Display: Endpunkte beider Wippen neu lernen.'),
			W.step < 0
				? el('button', { class: 'primary', onclick: () => { W.step = 0; startLive(stm); draw(); } }, 'Kalibrierung starten')
				: el('div', {}, stepBar,
					el('p', {}, text[W.step]),
					el('div', { class: 'stat-grid', style: { margin: '12px 0' } },
						el('div', { class: 'stat' }, el('small', {}, 'Links roh'), liveL),
						el('div', { class: 'stat' }, el('small', {}, 'Rechts roh'), liveR)),
					summary,
					el('div', { class: 'row', style: { marginTop: '12px' } },
						el('button', { class: 'primary', onclick: take }, W.step === 3 ? 'Ins Lenkrad schreiben' : 'Übernehmen'),
						el('button', { onclick: stopWizard }, 'Abbrechen'))));
		return box;
	}
	let liveSub = null;
	function startLive(stm) {
		liveSub?.stop();
		liveSub = conn.uds.subscribe(stm, [{ did: CLUTCH_LIVE.rawLeft, type: 'u16' }, { did: CLUTCH_LIVE.rawRight, type: 'u16' }], (v) => {
			if (!wizard) return;
			wizard.live = { l: v.get(CLUTCH_LIVE.rawLeft) ?? 0, r: v.get(CLUTCH_LIVE.rawRight) ?? 0 };
			wizard.onLive?.();
		});
	}
	function stopWizard() { liveSub?.stop(); liveSub = null; wizard = null; draw(); }
	async function resetAuto() {
		if (!(await confirmBox('Kalibrierung löschen', 'Die gespeicherten Endpunkte werden gelöscht, das Lenkrad lernt die Wege wieder automatisch beim Fahren.', 'Löschen'))) return;
		const stm = loaded.devs.get(DEV.STM).dev;
		try {
			await conn.uds.write(stm, CLUTCH_RESET_DID, 'bool', true);
			toast('Kalibrierung gelöscht', 'ok');
			await load();
		} catch (e) { toast(e.message, 'err'); }
	}

	// ---------------------------------------------------------------- LED-Farben
	const hex = (n) => '#' + (n >>> 0).toString(16).padStart(6, '0').slice(-6);

	/** Wo liegen die Farben? Lenkrad-ESP ab 1.8.0 (alle Lenkräder), sonst STM32 SideLeds (alte BasicGT3-Bestückung) */
	async function findLedSource() {
		const esp = conn.device(DEV.ESP);
		let espDir = null;
		if (esp && !esp.bootloader) {
			espDir = await conn.uds.directory(esp);
			if (espDir.byDid.has(LED_ESP.save)) {
				const slots = espDir.entries.filter((e) => e.did >= LED_ESP.first && e.did <= LED_ESP.last)
					.map((e) => ({ did: e.did, name: e.name, ...ledLabel(e.name) }));
				return { source: 'esp', dev: esp, save: LED_ESP.save, override: espDir.byDid.has(LED_ESP.override) ? LED_ESP.override : null, slots };
			}
		}
		const stm = conn.device(DEV.STM);
		if (stm && !stm.bootloader) {
			const dir = await conn.uds.directory(stm);
			if (dir.byDid.has(LED_STM.save)) {
				const slots = LED_STM.slots.filter((x) => dir.byDid.has(x.did)).map((x) => ({ ...x, ...ledLabel(x.name) }));
				return { source: 'stm', dev: stm, save: LED_STM.save, override: null, slots };
			}
		}
		if (!esp) return { error: `${DEVICE_NAMES[DEV.ESP]} nicht erreichbar` };
		if (espDir?.incomplete) return { error: 'Verzeichnis unvollständig (Funk) – neu laden' };
		return { error: 'Die Lenkrad-ESP-Firmware bietet die LED-Farben noch nicht an – dafür Lenkrad-ESP 1.8.0 oder neuer aufspielen (Seite Firmware).' };
	}

	async function loadLeds() {
		const out = { dev: null, source: null, slots: [], colors: new Map(), override: false, unsaved: false, busy: false, error: null };
		try {
			const src = await findLedSource();
			if (src.error) { out.error = src.error; return out; }
			Object.assign(out, src);
			const entries = [...out.slots.map((x) => ({ did: x.did, type: 'u32' })), { did: out.save, type: 'u8' }];
			if (out.override) entries.push({ did: out.override, type: 'u8' });
			const v = await conn.uds.read(out.dev, entries);
			for (const x of out.slots) if (v.has(x.did)) out.colors.set(x.did, hex(v.get(x.did)));
			out.unsaved = v.get(out.save) === 1;
			out.overrideOn = out.override ? v.get(out.override) === 1 : false;
			if (!out.colors.size) out.error = 'LED-Farben konnten nicht gelesen werden';
		} catch (e) {
			out.error = `Lesen fehlgeschlagen: ${e.message}`;
		}
		return out;
	}

	async function setLed(did, color) {
		try {
			await conn.uds.write(leds.dev, did, 'u32', parseInt(color.slice(1), 16));
			leds.colors.set(did, color);
			leds.unsaved = true;
		} catch (e) {
			toast(`LED-Farbe: ${e.message}`, 'err');
		}
		draw();
	}

	async function setOverride(on) {
		try {
			await conn.uds.write(leds.dev, leds.override, 'u8', on ? 1 : 0);
			leds.overrideOn = on;
			leds.unsaved = true;
		} catch (e) {
			toast(e.message, 'err');
		}
		draw();
	}

	async function ledCommand(cmd, okText) {
		leds.busy = true;
		draw();
		try {
			await conn.uds.write(leds.dev, leds.save, 'u8', cmd);
			toast(okText, 'ok');
			leds = await loadLeds();
		} catch (e) {
			toast(e.message, 'err');
			leds.busy = false;
		}
		draw();
	}

	function ledCard() {
		const head = el('div', { class: 'row' }, el('h2', { class: 'grow' }, 'LED-Farben'),
			leds.error ? null : el('span', { class: leds.unsaved ? 'warn-text' : 'muted' }, leds.unsaved ? 'nicht im Lenkrad gespeichert' : 'gespeichert'));
		if (leds.error) {
			return el('div', { class: 'card' }, head, el('p', { class: 'sub' }, leds.error));
		}
		const swatch = (x) => el('label', { class: 'swatch', title: x.hint || x.name || '' },
			el('input', { type: 'color', value: leds.colors.get(x.did) || '#000000', disabled: leds.busy || !leds.colors.has(x.did),
				onchange: (e) => setLed(x.did, e.target.value) }),
			x.hint ? `${x.label} (${x.hint})` : x.label);
		const sections = LED_KINDS.map((k) => {
			const items = leds.slots.filter((x) => x.kind === k.id);
			if (!items.length) return null;
			return el('div', { style: { marginTop: '12px' } },
				el('h3', { style: { margin: '4px 0' } }, k.title),
				k.hint ? el('p', { class: 'sub', style: { margin: '0 0 6px' } }, k.hint) : null,
				el('div', { class: 'swatch-grid' }, items.map(swatch)));
		});
		const intro = leds.source === 'stm'
			? 'Farben im STM32 (alte Bestückung, der STM32 treibt die LED-Kette). Treibt der Lenkrad-ESP die Kette, wirken sie nicht – dann Lenkrad-ESP 1.8.0 aufspielen.'
			: 'Eine Änderung ist sofort am Lenkrad zu sehen; „Im Lenkrad speichern“ behält sie auch nach dem Ausschalten. Tasten, Joysticks und Beschriftung zeigen diese Farben, solange SimHub die LEDs nicht steuert.';
		return el('div', { class: 'card' }, head,
			el('p', { class: 'sub' }, intro),
			leds.override ? el('label', { class: 'row', style: { gap: '8px', marginTop: '8px' } },
				el('input', { type: 'checkbox', checked: !!leds.overrideOn, disabled: leds.busy, onchange: (e) => setOverride(e.target.checked) }),
				el('span', {}, 'Diese Farben auch verwenden, während SimHub läuft (SimHub-Farben für Tasten, Joysticks und Beschriftung werden ignoriert)')) : null,
			sections,
			el('div', { class: 'row', style: { marginTop: '12px', gap: '8px' } },
				el('span', { class: 'grow' }),
				el('button', { class: 'small', disabled: leds.busy, onclick: () => ledCommand(3, 'Standardfarben gesetzt (noch nicht gespeichert)') }, 'Standardfarben'),
				el('button', { class: 'small', disabled: leds.busy || !leds.unsaved, onclick: () => ledCommand(2, 'Gespeicherte Farben wiederhergestellt') }, 'Verwerfen'),
				el('button', { class: 'primary small', disabled: leds.busy || !leds.unsaved, onclick: () => ledCommand(1, 'LED-Farben im Lenkrad gespeichert') }, 'Im Lenkrad speichern')));
	}

	// ---------------------------------------------------------------- Zeichnen
	function draw() {
		if (disposed) return;
		if (!conn.connected) {
			node.replaceChildren(el('div', { class: 'card empty' }, el('b', {}, 'Nicht verbunden'), 'Für die Einstellungen den Dongle verbinden.'));
			return;
		}
		const w = conn.wheel();
		const head = el('div', { class: 'page-head' },
			el('div', { class: 'grow' }, el('h1', {}, 'Einstellungen'),
				el('p', {}, w ? `${w.name} – die Werte liegen im Lenkrad und gelten sofort.` : 'Lenkrad wird gesucht …')),
			el('button', { onclick: () => { for (const t of loaded?.devs?.values() || []) if (t.dev) conn.uds.directories.delete(t.dev.key); load(); }, disabled: loading }, loading ? 'Lade …' : 'Neu laden'));
		if (!loaded || loading) {
			node.replaceChildren(head, el('div', { class: 'card empty' }, el('b', {}, loading ? 'Lese Einstellungen aus dem Lenkrad …' : 'Noch nichts geladen'),
				loading ? 'DID-Verzeichnis und Werte von Lenkrad-ESP, STM32 und Display.' : ''));
			return;
		}
		const cards = [];
		const anyUnavailable = loaded.list.some((s) => loaded.avail.get(s.key) === 'braucht neuere Firmware');
		if (anyUnavailable) {
			cards.push(el('div', { class: 'note warn' }, 'Einige Einstellungen bietet die Firmware noch nicht an (ausgegraut). Dafür braucht es die Einstellungs-DIDs aus docs/settings-dids.md in der jeweiligen Firmware.'));
		}
		for (const g of SETTING_GROUPS) {
			const items = loaded.list.filter((s) => s.group === g.id && !s.calib);
			const calib = g.id === 'clutch' && loaded.wheel?.analogClutch;
			if (!items.length && !calib) continue;
			cards.push(el('div', { class: 'card' }, el('h2', {}, g.title), el('p', { class: 'sub' }, g.hint), items.map(row),
				calib ? el('div', { style: { marginTop: '14px' } }, el('h3', { style: { margin: '8px 0' } }, 'Endpunkte (roh)'),
					loaded.list.filter((s) => s.calib).map(row)) : null));
			if (calib) cards.push(clutchWizard());
		}
		if (leds) cards.push(ledCard());
		if (loaded.list.some((s) => /unvollständig/.test(loaded.avail.get(s.key) || ''))) {
			cards.unshift(el('div', { class: 'note warn' }, 'Ein Teil des DID-Verzeichnisses kam über Funk nicht an. „Neu laden“ versucht es nochmal.'));
		}
		const n = pending.size;
		const bar = el('div', { class: 'save-bar' },
			el('span', { class: 'grow muted' }, n ? `${n} Änderung${n > 1 ? 'en' : ''} nicht gespeichert` : 'Alles gespeichert'),
			el('button', { disabled: !n, onclick: () => { pending.clear(); rowState.clear(); draw(); } }, 'Verwerfen'),
			el('button', { class: 'primary', disabled: !n, onclick: save }, 'Speichern'));
		node.replaceChildren(head, el('div', { class: 'stack' }, cards), bar);
	}

	draw();
	if (conn.connected) load();
	return {
		node,
		update: (why) => { if (why === 'devices' && conn.connected && !loading && (!loaded || (!loaded.wheel && conn.wheel()))) load(); },
		dispose: () => { disposed = true; liveSub?.stop(); },
	};
}
