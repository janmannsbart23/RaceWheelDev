/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * Live-Test – entspricht der Seite TEST am Display, für jedes Lenkrad:
 *   Tasten aus 0x400 (Gamepad-Taste N = Bit N-1), Kupplung/Bitepoint aus 0x401 (kommt ohnehin),
 *   bei analogen Wippen zusätzlich die Rohwerte des STM32 (DIDs 0x2018/0x2019, periodisch über 0x2A).
 */
import { el } from '../ui.js';
import { DEV, BUTTON_COUNT, CLUTCH_LIVE } from '../catalog.js';

export function render(ctx) {
	const { conn } = ctx;
	const node = el('div');
	const seen = new Set();
	let raf = 0, sub = null;

	const cells = Array.from({ length: BUTTON_COUNT }, (_, i) => el('div', { class: 'btn-cell', title: `Taste ${i + 1}` }, String(i + 1)));
	const lastPressed = el('b', {}, '–');
	const countSeen = el('span', { class: 'muted' });
	const bars = {};
	const mkBar = (k, label) => {
		const fill = el('i'), val = el('span'), mark = el('em', { hidden: true });
		bars[k] = { fill, val, mark };
		return [el('span', { class: 'muted' }, label), el('div', { class: 'bar' }, fill, mark, val)];
	};
	const rawBox = el('div');

	const frame = () => {
		const L = conn.live;
		const b = L.buttons;
		let pressed = null;
		for (let i = 0; i < BUTTON_COUNT; i++) {
			const on = ((b >> BigInt(i)) & 1n) === 1n;
			if (on) { seen.add(i); pressed = i + 1; }
			cells[i].classList.toggle('on', on);
			cells[i].classList.toggle('seen', !on && seen.has(i));
		}
		if (pressed) lastPressed.textContent = `Taste ${pressed}`;
		countSeen.textContent = `${seen.size} Tasten erkannt`;
		const c = L.clutch;
		const set = (k, v, mark) => {
			const B = bars[k];
			B.fill.style.width = `${v ?? 0}%`;
			B.val.textContent = v == null ? '–' : `${v} %`;
			if (mark != null) { B.mark.hidden = false; B.mark.style.left = `${mark}%`; }
		};
		set('left', c?.left); set('right', c?.right); set('comb', c?.combined, c?.bite); set('bite', c?.bite);
		raf = requestAnimationFrame(frame);
	};

	const startRaw = () => {
		const w = conn.wheel();
		const stm = conn.device(DEV.STM);
		if (!w?.analogClutch || !stm) { rawBox.replaceChildren(); return; }
		const l = el('b', { class: 'mono' }, '–'), r = el('b', { class: 'mono' }, '–'), mode = el('span', { class: 'muted small' });
		rawBox.replaceChildren(el('div', { class: 'card' },
			el('h2', {}, 'Rohwerte der Kupplungswippen'),
			el('p', { class: 'sub' }, 'ADC-Werte vom STM32, so wie die Kalibrierung sie sieht.'),
			el('div', { class: 'stat-grid' },
				el('div', { class: 'stat' }, el('small', {}, 'Links'), l),
				el('div', { class: 'stat' }, el('small', {}, 'Rechts'), r)),
			el('div', { style: { marginTop: '8px' } }, mode)));
		sub = conn.uds.subscribe(stm, [{ did: CLUTCH_LIVE.rawLeft, type: 'u16' }, { did: CLUTCH_LIVE.rawRight, type: 'u16' }], (v) => {
			l.textContent = v.get(CLUTCH_LIVE.rawLeft) ?? '–';
			r.textContent = v.get(CLUTCH_LIVE.rawRight) ?? '–';
			mode.textContent = sub?.mode === 'periodic' ? 'Übertragung: periodisch (0x2A, 50 ms)' : 'Übertragung: Abfrage (0x22) – Firmware ohne 0x2A oder ohne Raw-DIDs';
		});
	};

	const draw = () => {
		if (!conn.connected) {
			node.replaceChildren(el('div', { class: 'card empty' }, el('b', {}, 'Nicht verbunden'), 'Für den Live-Test den Dongle verbinden.'));
			return;
		}
		node.replaceChildren(
			el('div', { class: 'page-head' },
				el('div', { class: 'grow' }, el('h1', {}, 'Live-Test'), el('p', {}, 'Tasten, Encoder und Kupplung in Echtzeit – wie die Seite TEST am Display, für jedes Lenkrad.')),
				el('button', { onclick: () => { seen.clear(); } }, 'Zurücksetzen')),
			el('div', { class: 'stack' },
				el('div', { class: 'card' },
					el('div', { class: 'row' }, el('h2', { class: 'grow' }, 'Tasten'), countSeen, el('span', {}, 'Zuletzt: ', lastPressed)),
					el('p', { class: 'sub' }, 'Jede Taste einmal drücken: grüner Rand = schon gesehen. Encoder erscheinen als kurze Pulse auf zwei Tasten.'),
					el('div', { class: 'btn-grid' }, cells)),
				el('div', { class: 'card' },
					el('h2', {}, 'Kupplung'),
					el('p', { class: 'sub' }, 'Kombinierte Achse mit Bitepoint-Markierung (gelb).'),
					el('div', { class: 'bars' }, mkBar('left', 'Links'), mkBar('right', 'Rechts'), mkBar('comb', 'Kombiniert'), mkBar('bite', 'Bitepoint'))),
				rawBox));
		startRaw();
	};
	draw();
	raf = requestAnimationFrame(frame);
	return {
		node,
		update: (why) => { if (why === 'devices' && !sub) startRaw(); },
		dispose: () => { cancelAnimationFrame(raf); sub?.stop(); },
	};
}
