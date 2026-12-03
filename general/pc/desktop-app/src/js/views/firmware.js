/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * Firmware: Update über den Dongle (UDS, Ablauf aus core.js) und USB-Erstinstallation (esptool-js).
 * Gleiche Regeln wie im Web-Flasher: Variante des Lenkrads, Chip-Revision beim Display, UDS-Schlüssel
 * aus dem Release oder aus App → UDS-Schlüssel.
 */
import * as C from '../../shared/js/core.js';
import { el, toast, confirmBox, vcmp } from '../ui.js';
import { DEV, DEVICE_NAMES } from '../catalog.js';

const INSTALL_GROUPS = [
	{ label: 'Lenkrad-ESP32', type: DEV.ESP },
	{ label: 'Display (Chip-Revision wird erkannt)', type: DEV.DISPLAY, group: true },
	{ label: 'USB-Dongle', type: DEV.DONGLE },
];

export function render(ctx) {
	const { conn, fw, store } = ctx;
	const node = el('div');
	const own = new Map();          // dev.key -> {name, bytes}
	const choice = new Map();       // dev.key -> product id
	let signal = { cancelled: false };

	// ---------------------------------------------------------------- Fortschritt
	const bar = el('div');
	const progText = el('span', { class: 'muted' });
	const progTitle = el('h2', { class: 'grow' });
	const logBox = el('div', { class: 'log' });
	const btnCancel = el('button', { class: 'small', onclick: () => { signal.cancelled = true; btnCancel.disabled = true; } }, 'Abbrechen');
	const progCard = el('div', { class: 'card', hidden: true },
		el('div', { class: 'row' }, progTitle, btnCancel),
		el('div', { class: 'progress', style: { margin: '12px 0 6px' } }, bar), progText,
		el('div', { style: { marginTop: '10px' } }, logBox));
	const log = (t) => { logBox.append(`${new Date().toLocaleTimeString('de-DE')}  ${t}\n`); logBox.scrollTop = logBox.scrollHeight; };
	const setProgress = (done, total, text) => { bar.style.width = `${Math.round((100 * done) / Math.max(1, total))}%`; if (text) progText.textContent = text; };
	const begin = (title) => {
		ctx.busy = true;
		conn.uds.paused = true;
		signal = { cancelled: false };
		progCard.hidden = false;
		progTitle.textContent = title;
		logBox.textContent = '';
		btnCancel.disabled = false;
		bar.style.background = '';
		setProgress(0, 1, 'Starte …');
	};
	const end = (ok, text) => {
		ctx.busy = false;
		conn.uds.paused = false;
		btnCancel.disabled = true;
		bar.style.width = '100%';
		bar.style.background = ok ? 'var(--ok)' : 'var(--err)';
		progText.textContent = text;
		log(text);
		toast(text, ok ? 'ok' : 'err');
		draw();
	};

	const key = () => {
		try { return conn.getKey() || (fw.manifest?.udsKey ? C.parseKey(fw.manifest.udsKey) : null); } catch (e) { return null; }
	};

	// ---------------------------------------------------------------- Update über Funk
	async function update(dev, prod, ownFile) {
		const name = DEVICE_NAMES[dev.type];
		const label = ownFile ? `${name} ← ${ownFile.name}` : `${name} → ${prod.version}`;
		if (!(await confirmBox('Firmware-Update', `${label}\n\nLenkrad eingeschaltet lassen und den Dongle nicht abziehen. Jetzt starten?`, 'Update starten'))) return false;
		begin(label);
		try {
			let bytes, fileName;
			if (ownFile) { bytes = ownFile.bytes; fileName = ownFile.name; } else {
				setProgress(0, 1, 'Lade Firmware …');
				bytes = await fw.fetchFile(prod.update.file, prod.update.sha256);
				fileName = fw.fileNameFor(prod);
			}
			const image = C.prepareUpdateImage(dev.type, fileName, bytes);
			if (image.info) log(`Image: ${image.info.chip}${image.info.appVersion ? `, ${image.info.project} ${image.info.appVersion}` : ''}`);
			const res = await C.flashDevice({
				link: conn.link, dev, image, key: key(), discovery: conn.disc, signal, progress: setProgress, log,
				opts: C.LINK_PROFILES[store.get('linkProfile', 'wireless')],
			});
			if (!ownFile && res.version && res.version !== prod.version && conn.kind !== 'demo') end(false, `Geflasht, aber das Gerät meldet ${res.version} statt ${prod.version}.`);
			else if (res.version) end(true, `Fertig – ${name} läuft mit ${res.version}.`);
			else end(true, 'Geflasht. Das Gerät hat sich noch nicht gemeldet – Lenkrad ggf. aus- und einschalten.');
			return true;
		} catch (e) {
			const boot = e.inBootloader ? ' Das Gerät bleibt im Bootloader – Update einfach erneut starten.' : '';
			end(false, e instanceof C.CancelledError ? `Abgebrochen.${boot}` : `Fehler: ${e.message}.${boot}`);
			console.error(e);
			return false;
		}
	}

	async function pickOwn(dev) {
		const t = C.DEVICE_TYPES[dev.type];
		const f = await window.rwHost?.pickFirmwareFile(t.image === 'esp'
			? [{ name: 'ESP32-Firmware', extensions: ['bin'] }]
			: [{ name: 'STM32-Firmware', extensions: ['hex', 'bin'] }]);
		if (!f) return;
		try {
			C.prepareUpdateImage(dev.type, f.name, f.data);
			own.set(dev.key, { name: f.name, bytes: f.data });
			choice.set(dev.key, 'own');
		} catch (e) { toast(e.message, 'err'); }
		draw();
	}

	// ---------------------------------------------------------------- USB-Installation
	async function usbInstall(sel, erase) {
		if (!('serial' in navigator)) return;
		const value = sel.value;
		if (!value) return;
		if (conn.kind === 'serial') { toast('Für die USB-Installation erst den Dongle trennen (gleicher Port-Typ)', 'err'); }
		ctx.setPortHint((p) => p.vendorId === 0x303a);
		let port;
		try { port = await navigator.serial.requestPort(); } catch (e) { return; }
		begin('USB-Installation');
		btnCancel.disabled = true;
		let espConn = null, mod;
		try {
			mod = await import('../../shared/js/install.js');
			setProgress(0, 1, 'Verbinde mit dem ESP32 (Download-Modus) …');
			try {
				espConn = await mod.connectEsp(port, log);
			} catch (e) {
				throw new Error(`Keine Verbindung zum ESP32 (${e.message}). BOOT halten, RESET drücken oder neu einstecken, BOOT loslassen, nochmal versuchen`);
			}
			log(`Erkannt: ${espConn.description}`);
			let prod;
			if (value.startsWith('group:')) {
				const type = Number(value.slice(6));
				const list = mod.candidatesFor(fw.products.filter((p) => p.type === type), espConn.chip, espConn.rev);
				if (!list.length) throw new Error(`Kein Paket für ${espConn.description} in diesem Release`);
				prod = list[0];
			} else {
				prod = fw.products.find((p) => p.id === value);
				if (prod.chip !== espConn.chip) throw new Error(`Angeschlossen ist ein ${espConn.chip}, „${prod.name}“ ist für ${prod.chip}. Richtiges Gerät/richtiger Port?`);
				if (!mod.candidatesFor([prod], espConn.chip, espConn.rev).length) throw new Error(`„${prod.name}“ passt nicht zur Chip-Revision ${C.fmtRev(espConn.rev)}`);
			}
			if (prod.type === DEV.DISPLAY && espConn.rev != null) store.set('displayRev', espConn.rev);
			progTitle.textContent = `${prod.name} · ${prod.version}`;
			await mod.installProduct(espConn, prod, {
				fetchFile: (rel, sha) => fw.fetchFile(rel, sha), eraseAll: erase, onProgress: setProgress, log,
			});
			end(true, `Fertig – ${prod.name} ${prod.version} ist installiert. Das Gerät startet neu.`);
		} catch (e) {
			console.error(e);
			end(false, `Fehler: ${e.message}.`);
		} finally {
			if (espConn) await mod.disconnectEsp(espConn);
			else try { await port.close(); } catch (e) { /* */ }
		}
	}

	// ---------------------------------------------------------------- Zeichnen
	function draw() {
		if (ctx.busy) return;   // während eines Updates nichts neu aufbauen
		const w = conn.wheel();
		const devs = conn.connected ? conn.devices().filter((d) => d.type !== DEV.DONGLE) : [];

		const profile = el('select', { onchange: (e) => store.set('linkProfile', e.target.value) },
			Object.entries(C.LINK_PROFILES).map(([k, p]) => el('option', { value: k, selected: store.get('linkProfile', 'wireless') === k }, p.label)));

		const rows = devs.map((d) => {
			const prods = fw.productsFor(d, w, conn.stmVariant);
			const sel = el('select', {
				onchange: (e) => {
					if (e.target.value === 'pick') { e.target.value = choice.get(d.key) || prods[0]?.id || ''; pickOwn(d); return; }
					choice.set(d.key, e.target.value);
					const p = prods.find((x) => x.id === e.target.value);
					if (d.type === DEV.STM && p?.variant != null) store.set('stmVariant', p.variant);
					draw();
				},
			},
			prods.map((p) => el('option', { value: p.id, selected: choice.get(d.key) === p.id }, `${p.name} · ${p.version}`)),
			own.has(d.key) ? el('option', { value: 'own', selected: choice.get(d.key) === 'own' }, `Eigene Datei: ${own.get(d.key).name}`) : null,
			window.rwHost ? el('option', { value: 'pick' }, 'Eigene Datei wählen …') : null);
			if (!prods.length && !own.has(d.key)) sel.prepend(el('option', { value: '' }, 'kein Paket im Release'));
			const cur = choice.get(d.key) || prods[0]?.id;
			const prod = prods.find((p) => p.id === cur);
			const isOwn = cur === 'own';
			const newer = prod && vcmp(prod.version, d.version) > 0;
			const status = d.bootloader ? el('span', { class: 'chip warn' }, 'im Bootloader – neu flashen')
				: isOwn ? el('span', { class: 'chip info' }, 'eigene Datei')
					: !prod ? el('span', { class: 'chip' }, '–')
						: newer ? el('span', { class: 'chip info' }, 'Update verfügbar')
							: vcmp(prod.version, d.version) === 0 ? el('span', { class: 'chip ok' }, 'aktuell') : el('span', { class: 'chip warn' }, 'Gerät ist neuer');
			return el('tr', {},
				el('td', {}, el('b', {}, DEVICE_NAMES[d.type]), el('div', { class: 'muted small' }, `Nr. ${d.nr}`)),
				el('td', { class: 'mono' }, d.version),
				el('td', {}, sel),
				el('td', {}, status),
				el('td', { style: { textAlign: 'right' } }, el('button', {
					class: newer || d.bootloader || isOwn ? 'primary small' : 'small',
					disabled: !conn.connected || (!prod && !isOwn),
					onclick: () => update(d, prod, isOwn ? own.get(d.key) : null),
				}, d.bootloader ? 'Neu flashen' : 'Flashen')));
		});

		const outdated = devs.filter((d) => {
			const p = fw.productsFor(d, w, conn.stmVariant)[0];
			return !d.bootloader && p && vcmp(p.version, d.version) > 0;
		});

		const radioCard = el('div', { class: 'card' },
			el('div', { class: 'row' },
				el('h2', { class: 'grow' }, 'Update über Funk'),
				el('span', { class: 'muted small' }, 'Verbindung'), profile,
				el('button', {
					class: 'primary', disabled: !outdated.length,
					onclick: async () => {
						for (const d of outdated) {
							const fresh = conn.devices().find((x) => x.key === d.key) || d;
							if (!(await update(fresh, fw.productsFor(fresh, conn.wheel(), conn.stmVariant)[0], null))) break;
						}
					},
				}, outdated.length ? `Alle aktualisieren (${outdated.length})` : 'Alles aktuell')),
			el('p', { class: 'sub' }, 'Über den Dongle, ohne Kabel zum Lenkrad. Die Reihenfolge ist egal, jedes Gerät startet danach von selbst neu.'),
			!conn.connected ? el('div', { class: 'note' }, 'Erst den Dongle verbinden.')
				: rows.length ? el('table', {}, el('thead', {}, el('tr', {}, ['Gerät', 'Installiert', 'Paket', 'Status', ''].map((h) => el('th', {}, h)))), el('tbody', {}, rows))
					: el('div', { class: 'note' }, 'Noch keine Geräte gefunden. Lenkrad einschalten.'));

		// USB
		const opts = [];
		for (const g of INSTALL_GROUPS) {
			const ps = fw.products.filter((p) => p.type === g.type && p.install);
			if (!ps.length) continue;
			if (g.group) opts.push(el('option', { value: `group:${g.type}` }, `${g.label} · ${ps[0].version}`));
			else for (const p of ps) opts.push(el('option', { value: p.id }, `${p.name} · ${p.version}`));
		}
		const usbSel = el('select', { style: { minWidth: '320px' } }, opts.length ? opts : el('option', { value: '' }, 'Kein Release mit USB-Paketen geladen'));
		const last = store.get('installChoice');
		if (last && [...usbSel.options].some((o) => o.value === last)) usbSel.value = last;
		usbSel.onchange = () => store.set('installChoice', usbSel.value);
		const erase = el('input', { type: 'checkbox' });
		const usbCard = el('div', { class: 'card' },
			el('h2', {}, 'USB-Erstinstallation'),
			el('p', { class: 'sub' }, 'Für neue Hardware, den Dongle oder wenn ein Gerät gar nicht mehr startet: schreibt Bootloader, Partitionstabelle, UDS-Bootloader und App per USB.'),
			el('div', { class: 'row' }, usbSel,
				el('label', { class: 'row', style: { gap: '6px' } }, erase, 'Ganzen Flash löschen'),
				el('button', { class: 'primary', disabled: !opts.length || conn.kind === 'demo', onclick: () => usbInstall(usbSel, erase.checked) }, 'Gerät wählen und installieren')),
			el('p', { class: 'muted small', style: { marginTop: '10px' } }, 'Gerät per USB anstecken. Startet es nicht im Download-Modus: BOOT halten, RESET drücken, BOOT loslassen.'));

		const srcCard = el('div', { class: 'note', style: { marginBottom: '16px' } },
			el('div', { class: 'row' },
				el('span', { class: 'grow' }, fw.manifest ? `Firmware-Quelle: ${fw.label} · ${fw.products.length} Pakete` : `Firmware-Quelle: ${fw.error || 'nicht geladen'}`),
				conn.kind !== 'demo' ? el('button', { class: 'small', onclick: async () => { await fw.load(); draw(); } }, 'Neu laden') : null,
				el('button', { class: 'small', onclick: () => ctx.nav('app') }, 'Ändern')));

		node.replaceChildren(
			el('div', { class: 'page-head' }, el('div', {}, el('h1', {}, 'Firmware'), el('p', {}, 'Lenkrad-ESP, STM32 und Display aktualisieren, Geräte per USB neu installieren.'))),
			srcCard, progCard, el('div', { class: 'stack' }, radioCard, usbCard));
	}
	draw();
	return { node, update: (why) => { if (why === 'devices') draw(); } };
}
