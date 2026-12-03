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
	2: { id: 'advancedgt3', name: 'AdvancedGT3', display: false, analogClutch: false },
	3: { id: 'advanceddisplay', name: 'AdvancedDisplayWheel', display: true, analogClutch: false },
	4: { id: 'wirelessdisplay', name: 'WirelessDisplay', display: true, analogClutch: false, noStm: true },
	5: { id: 'advanceddisplayclutch', name: 'AdvancedDisplayWheel Clutch', display: true, analogClutch: true },
};

/** Lenkrad aus ESP-Variante und (optional) STM32-Variante bestimmen */
export function wheelFor(espVariant, stmVariant) {
	if (espVariant === 3 && stmVariant === 5) return { variant: 5, ...WHEELS[5] };
	if (espVariant && WHEELS[espVariant]) return { variant: espVariant, ...WHEELS[espVariant] };
	return null;
}

/*
 * Tasten-LEDs BasicGT3: feste Slots wie im SimHub-Plugin (WheelProfiles.cs), Frame 0x210 [slot R G B].
 * Slot 0 von "rechts oben" fehlt absichtlich: den steuert die Pit-Limiter-Telemetrie.
 */
export const LED_SLOTS = {
	basicgt3: [
		{ id: 0, label: 'Links oben 1' }, { id: 1, label: 'Links oben 2' }, { id: 2, label: 'Links oben 3' },
		{ id: 3, label: 'Links unten' }, { id: 4, label: 'Rechts oben 1' }, { id: 5, label: 'Rechts oben 2' },
		{ id: 6, label: 'Rechts unten' }, { id: 7, label: 'Daumenencoder links' }, { id: 8, label: 'Daumenencoder rechts' },
	],
};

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
	{ id: 'display', title: 'Display', hint: 'Helligkeit, Banner-Zeit und gewählte Dashboard-Seite.' },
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
