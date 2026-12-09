/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * catalog.js – was die App über Lenkräder, Geräte und Einstellungen weiß
 *
 * Einstellungen laufen über UDS (0x22 lesen, 0x2E schreiben) an das Gerät, dem sie gehören. Die IDs
 * sind in docs/settings-dids.md beschrieben und müssen in der Firmware so angelegt werden
 * (UDS_EXPOSE_RW_FN …). Die App fragt vorher das DID-Verzeichnis (0xFD00) ab und zeigt nur, was das
 * Gerät wirklich anbietet – ältere Firmware zeigt den Hinweis "braucht neuere Firmware".
 */

export const DEV = { STM: 0x05, ESP: 0x06, DONGLE: 0x07, DISPLAY: 0x08 };

export const DEVICE_NAMES = {
	[DEV.STM]: 'Lenkrad STM32',
	[DEV.ESP]: 'Lenkrad ESP32',
	[DEV.DONGLE]: 'USB-Dongle',
	[DEV.DISPLAY]: 'Display (ESP32-P4)',
};

/*
 * Lenkräder nach Variante. Der Lenkrad-ESP meldet 1..4 (0x401 Byte 4), beide Display-Räder melden 3;
 * das STM32 unterscheidet sie über DID 0x0100 (3 digital, 5 analoge Kupplungswippen).
 */
export const WHEELS = {
	1: { id: 'basicgt3', name: 'BasicGT3', display: false, analogClutch: false, ledSlots: true },
	2: { id: 'advancedgt3', name: 'AdvancedGT3', display: false, analogClutch: false, ledSlots: true },
	3: { id: 'advanceddisplay', name: 'AdvancedDisplayWheel', display: true, analogClutch: false, ledSlots: true },
	4: { id: 'wirelessdisplay', name: 'WirelessDisplay', display: true, analogClutch: false, noStm: true },
	5: { id: 'advanceddisplayclutch', name: 'AdvancedDisplayWheel Clutch', display: true, analogClutch: true, ledSlots: true },
};

/** Lenkrad aus ESP-Variante und (optional) STM32-Variante bestimmen */
export function wheelFor(espVariant, stmVariant) {
	if (espVariant === 3 && stmVariant === 5) return { variant: 5, ...WHEELS[5] };
	if (espVariant && WHEELS[espVariant]) return { variant: espVariant, ...WHEELS[espVariant] };
	return null;
}

/*
 * LED-Farben (Tasten, Daumen-/Seiten-Encoder, Joysticks, Beschriftung).
 *
 * Lenkrad-ESP ab 1.8.0 (treibt die Kette bei allen Lenkrädern): Plätze 0x2040 + n, u32 0x00RRGGBB,
 * Namen aus der LED-Tabelle der Firmware („led_leftButtonsTop_2“), Anzahl aus dem DID-Verzeichnis.
 * LED_ESP.override 0 = nur ohne SimHub, 1 = auch mit SimHub. LED_ESP.save: schreiben 1 = speichern,
 * 2 = verwerfen, 3 = Standardfarben; lesen 1 = ungespeichert. Farben wirken sofort (RAM).
 *
 * Alte Bestückung BasicGT3 (STM32 treibt die Kette): SideLeds.cpp im STM32, gleiche Logik.
 */
export const LED_ESP = { first: 0x2040, last: 0x205f, override: 0x2030, save: 0x2031 };
export const LED_STM = {
	save: 0x111f,
	slots: [
		{ did: 0x1114, name: 'led_leftButtonsTop_1' }, { did: 0x1115, name: 'led_leftButtonsTop_2' }, { did: 0x1116, name: 'led_leftButtonsTop_3' },
		{ did: 0x1117, name: 'led_leftButtonsBot_1' }, { did: 0x1110, name: 'led_leftThumbEncoder' },
		{ did: 0x1119, name: 'led_rightButtonsTop_1', hint: 'im Spiel Pit-Limiter' }, { did: 0x111a, name: 'led_rightButtonsTop_2' },
		{ did: 0x111b, name: 'led_rightButtonsTop_3' }, { did: 0x111c, name: 'led_rightButtonsBot_1' }, { did: 0x1112, name: 'led_rightThumbEncoder' },
	],
};

const LED_SEGMENT_NAMES = {
	leftButtonsTop: ['button', 'Taste links oben'], leftButtonsBot: ['button', 'Taste links unten'],
	rightButtonsTop: ['button', 'Taste rechts oben'], rightButtonsBot: ['button', 'Taste rechts unten'],
	leftThumbEncoder: ['encoder', 'Daumenencoder links'], rightThumbEncoder: ['encoder', 'Daumenencoder rechts'],
	leftSideEncoder: ['encoder', 'Seitenencoder links'], rightSideEncoder: ['encoder', 'Seitenencoder rechts'],
	leftJoystick: ['joystick', 'Joystick links'], rightJoystick: ['joystick', 'Joystick rechts'],
	leftTitle: ['title', 'Beschriftung links'], middleTitle: ['title', 'Beschriftung Mitte'], rightTitle: ['title', 'Beschriftung rechts'],
};
export const LED_KINDS = [
	{ id: 'button', title: 'Tasten' },
	{ id: 'encoder', title: 'Encoder', hint: 'Zeigen ihre Farbe immer, auch während SimHub läuft.' },
	{ id: 'joystick', title: 'Joysticks' },
	{ id: 'title', title: 'Beschriftung' },
	{ id: 'other', title: 'Weitere' },
];

/** Firmware-Name eines LED-Platzes → { kind, label } */
export function ledLabel(name) {
	const m = /^led_([A-Za-z]+?)(?:_(\d+))?$/.exec(name || '');
	const seg = m && LED_SEGMENT_NAMES[m[1]];
	if (!seg) return { kind: 'other', label: name || '?' };
	return { kind: seg[0], label: m[2] ? `${seg[1]} ${m[2]}` : seg[1] };
}

/*
 * Einstellungen. Felder:
 *   dev      Gerätetyp, dem die Einstellung gehört
 *   did      UDS-DID (Wert little endian, Typ wie im Verzeichnis)
 *   type     'bool' | 'u8' | 'u16'
 *   control  'slider' | 'number' | 'toggle' | 'select' | 'offOrRange' (0 = aus, sonst min..max)
 *   when     (wheel) => bool  – nur für bestimmte Lenkräder
 *   group    Abschnitt in der Oberfläche
 */
export const SETTING_GROUPS = [
	{ id: 'clutch', title: 'Kupplung', hint: 'Wie die Seite CLUTCH SETUP am Display (Multiswitch-Stellung 6).' },
	{ id: 'leds', title: 'LEDs', hint: 'Startanimation und Stromgrenze der LED-Kette am Lenkrad-ESP.' },
	{ id: 'notify', title: 'Meldungen', hint: 'Banner am Display, wie die Seite SETTINGS (Multiswitch-Stellung 7).' },
	{ id: 'display', title: 'Display', hint: 'Helligkeit, Banner-Zeit, Dashboard-Seite und Ansichten der RACE-Seite.' },
];

const ALL = () => true;
const DISPLAY = (w) => !!w?.display;
const ANALOG = (w) => !!w?.analogClutch;

export const SETTINGS = [
	// ---------------------------------------------------------------- Lenkrad-ESP
	{ key: 'bitepoint', dev: DEV.ESP, did: 0x2000, type: 'u8', group: 'clutch', label: 'Bitepoint',
		control: 'slider', min: 0, max: 100, unit: '%', when: ALL,
		help: 'Schleifpunkt der kombinierten Kupplungsachse (Multiswitch PAGE + rechter Encoder).' },
	{ key: 'ledIntro', dev: DEV.ESP, did: 0x2001, type: 'u8', group: 'leds', label: 'Startanimation',
		control: 'select', options: [[0, 'Aus'], [1, 'Zündung'], [2, 'Welle'], [3, 'Atmen'], [9, 'Verdrahtungstest']], when: ALL },
	{ key: 'ledMaxCurrent', dev: DEV.ESP, did: 0x2002, type: 'u16', group: 'leds', label: 'Stromgrenze LED-Kette',
		control: 'offOrRange', min: 500, max: 3000, step: 50, unit: 'mA', offLabel: 'ohne Grenze', when: ALL,
		help: 'Dauerstrom (Mittel über ~2 s). Zu helle Frames werden abgedunkelt.' },
	{ key: 'page', dev: DEV.ESP, did: 0x2003, type: 'u8', group: 'display', label: 'Dashboard-Seite',
		control: 'select', options: [[0, '0 Original Main'], [1, '1 Original Second'], [2, '2 RACE'], [3, '3 Rundinstrument'],
			[4, '4 F1 2026'], [5, '5 Neon'], [6, '6 Langstrecke'], [7, '7 Delta-Ampel'], [8, '8 Pedal-Spur']], when: DISPLAY },

	// ---------------------------------------------------------------- STM32 (analoge Kupplungswippen)
	{ key: 'clLeftRel', dev: DEV.STM, did: 0x2010, type: 'u16', group: 'clutch', label: 'Links losgelassen',
		control: 'number', min: 0, max: 4095, unit: 'roh', when: ANALOG, calib: 'left.released' },
	{ key: 'clLeftPull', dev: DEV.STM, did: 0x2011, type: 'u16', group: 'clutch', label: 'Links gezogen',
		control: 'number', min: 0, max: 4095, unit: 'roh', when: ANALOG, calib: 'left.pulled' },
	{ key: 'clRightRel', dev: DEV.STM, did: 0x2012, type: 'u16', group: 'clutch', label: 'Rechts losgelassen',
		control: 'number', min: 0, max: 4095, unit: 'roh', when: ANALOG, calib: 'right.released' },
	{ key: 'clRightPull', dev: DEV.STM, did: 0x2013, type: 'u16', group: 'clutch', label: 'Rechts gezogen',
		control: 'number', min: 0, max: 4095, unit: 'roh', when: ANALOG, calib: 'right.pulled' },
	{ key: 'clDeadzone', dev: DEV.STM, did: 0x2014, type: 'u8', group: 'clutch', label: 'Totzone',
		control: 'slider', min: 0, max: 20, unit: '%', when: ANALOG, help: 'An beiden Enden der Hebel.' },

	// ---------------------------------------------------------------- Display
	{ key: 'nLap', dev: DEV.DISPLAY, did: 0x2020, type: 'u8', group: 'notify', label: 'Rundenzeit',
		control: 'select', options: [[0, 'Aus'], [1, 'Nur neue Bestzeit'], [2, 'Jede Runde']], when: DISPLAY },
	{ key: 'nFuel', dev: DEV.DISPLAY, did: 0x2021, type: 'u8', group: 'notify', label: 'Wenig Sprit',
		control: 'offOrRange', min: 1, max: 5, unit: 'Runden', offLabel: 'aus', when: DISPLAY },
	{ key: 'nInvalid', dev: DEV.DISPLAY, did: 0x2022, type: 'bool', group: 'notify', label: 'Runde ungültig', control: 'toggle', when: DISPLAY },
	{ key: 'nPosition', dev: DEV.DISPLAY, did: 0x2023, type: 'bool', group: 'notify', label: 'Position gewonnen/verloren', control: 'toggle', when: DISPLAY },
	{ key: 'nTyreHot', dev: DEV.DISPLAY, did: 0x2024, type: 'u8', group: 'notify', label: 'Reifen heiß ab',
		control: 'offOrRange', min: 90, max: 130, step: 5, unit: '°C', offLabel: 'aus', when: DISPLAY },
	{ key: 'nBrakeHot', dev: DEV.DISPLAY, did: 0x2025, type: 'u16', group: 'notify', label: 'Bremsen heiß ab',
		control: 'offOrRange', min: 400, max: 1000, step: 50, unit: '°C', offLabel: 'aus', when: DISPLAY },
	{ key: 'nFlags', dev: DEV.DISPLAY, did: 0x2026, type: 'bool', group: 'notify', label: 'Flaggen', control: 'toggle', when: DISPLAY },
	{ key: 'nLink', dev: DEV.DISPLAY, did: 0x2027, type: 'bool', group: 'notify', label: 'Funk / Telemetrie verloren', control: 'toggle', when: DISPLAY },
	{ key: 'bannerTime', dev: DEV.DISPLAY, did: 0x2028, type: 'u8', group: 'display', label: 'Banner-Zeit',
		control: 'slider', min: 2, max: 6, unit: 's', when: DISPLAY },
	{ key: 'brightness', dev: DEV.DISPLAY, did: 0x2029, type: 'u8', group: 'display', label: 'Helligkeit',
		control: 'slider', min: 10, max: 100, step: 10, unit: '%', when: DISPLAY },
	{ key: 'raceGearView', dev: DEV.DISPLAY, did: 0x202A, type: 'u8', group: 'display', label: 'RACE: Gang-Kachel',
		control: 'select', options: [[0, 'Gang'], [1, 'Pedal-Verlauf 5 s']], when: DISPLAY },
	{ key: 'raceTyreView', dev: DEV.DISPLAY, did: 0x202B, type: 'u8', group: 'display', label: 'RACE: Reifen-Kachel',
		control: 'select', options: [[0, 'Reifen'], [1, 'Bremstemperatur'], [2, 'Pedal-Verlauf 5 s']], when: DISPLAY },
	{ key: 'shiftCue', dev: DEV.DISPLAY, did: 0x202C, type: 'u8', group: 'display', label: 'RACE: Schaltpunkt',
		control: 'select', options: [[0, 'Rahmen'], [1, 'Rahmen + Blinken'], [2, 'Aus']], when: DISPLAY },
];

/* Nur lesbare Live-Werte für die Kupplungs-Kalibrierung (STM32) */
export const CLUTCH_LIVE = { rawLeft: 0x2018, rawRight: 0x2019 };
/* Aktion: Kalibrierung löschen, zurück zum automatischen Lernen (STM32, Schreiben von 1) */
export const CLUTCH_RESET_DID = 0x2015;

/* Bekannte DIDs für die Diagnose (Namen kommen sonst aus dem Verzeichnis des Geräts) */
export const KNOWN_DIDS = {
	0x0001: 'Bootloader-Version', 0x0002: 'Firmware-Version', 0x0003: 'Gerätetyp', 0x0004: 'Gerätenummer',
	0x000b: 'App läuft', 0x000f: 'Startzähler', 0x0017: 'Library-Version', 0x0100: 'Lenkrad-Variante',
	0x0120: 'Funk: empfangen', 0x0121: 'Funk: verloren', 0x0122: 'Funk: gesendet', 0x0123: 'Funk: fehlgeschlagen',
	0x0124: 'Funk: Wiederholungen', 0x0125: 'Funk: Puffer voll', 0x0126: 'Funk: Duplikate',
	0x0127: 'Funk→CAN-Warteschlange voll', 0x0128: 'CAN: Senden fehlgeschlagen', 0x0129: 'CAN: Bus-off',
	0x012a: 'CAN: Neustarts', 0x012b: 'CAN-Zustand',
};

/* Funk-/CAN-Statistik, die die Diagnose-Seite gezielt liest (Lenkrad-ESP) */
export const RADIO_DIDS = [0x0120, 0x0121, 0x0122, 0x0123, 0x0124, 0x0125, 0x0126, 0x0127, 0x0128, 0x0129, 0x012a, 0x012b];

export const CAN_STATES = { 0: 'aktiv', 1: 'Warnung', 2: 'passiv', 4: 'Bus-off' };

/*
 * Tasten im Live-Test: Bit (N-1) der Tastenmaske 0x400 = Gamepad-Taste N. Die Belegung hängt vom
 * Lenkrad ab; ohne Bild zeigt die App ein Raster 1..64 und benennt bekannte Encoder-Paare.
 */
export const BUTTON_COUNT = 64;
