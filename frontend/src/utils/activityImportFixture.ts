import { strToU8, zipSync } from 'fflate';

// Test fixture: a workbook laid out like the annual "Datenliste 2027 - Pfadi Hü" (.xlsm):
// title in A2, header row 5 (A "Termin", G "Aktivität", H "Wer?"), month rows in A,
// weekday formulas in A/C, start/end dates as Excel serial dates in D/F, "-" in B/E,
// and a "LEGENDE:" row (the legend itself is an image in the real file).

type MonthRow = ['month', string];
type DateRow = [string, string | null, string, string];
type FixtureRow = MonthRow | DateRow;

export const DATENLISTE_2027_ROWS: FixtureRow[] = [
	['month', "Januar"],
	["2027-01-09", null, "Sternsingen", "L, PI, P, W"],
	["2027-01-18", null, "AL-Höck & Stufenhöck 19.30 Uhr", "AL, StL, L, ER, Präs"],
	["2027-01-18", null, "APV Fondueplausch 18:00 Uhr", "AL, StL, L, Präs, APV"],
	["2027-01-23", null, "Aktivität", "L, PI, P, W, B"],
	['month', "Februar"],
	["2027-02-04", null, "Schmutziger Donnerstag", ""],
	["2027-02-06", "2027-02-21", "Sportferien", ""],
	["2027-02-11", null, "Plauschabend Wölfli / Pfadi", "L, PI, P, W"],
	["2027-02-21", null, "Gufè Abgabetermin", "AL, StL, L, Präs"],
	["2027-02-22", null, "Thinking Day", ""],
	["2027-02-22", null, "Stufenhöck 19:30 Uhr", "StL, L"],
	["2027-02-27", null, "Aktivität", "L, PI, P, W, B"],
	["2027-02-27", "2027-02-28", "Pioweekend", "PIL, PI"],
	['month', "März"],
	["2027-03-06", null, "Pfadi Menzingen PFUHT", "Interessierte P"],
	["2027-03-06", "2027-03-07", "Leiterweekend", "AL, StL, L, Präs"],
	["2027-03-13", null, "PBS Schnuppertag", "L, PI, P, W, B"],
	["2027-03-13", null, "Elternnachmittag Wölfe", "StL, L, E"],
	["2027-03-14", null, "Palmzweige sammeln", "Eingeteilte L"],
	["2027-03-17", null, "Palmzweige binden (am Abend)", "L, PI, P"],
	["2027-03-18", null, "Stufenleitenden-Znacht", "StL"],
	["2027-03-20", "2027-03-21", "Asola Planungsweekend", "L"],
	["2027-03-20", "2027-03-21", "Palmzweige verteilen in der Kirche", "Eingeteilte L"],
	["2027-03-26", "2027-04-02", "I-CH Basis-/Aufbaukurs", "Interessierte L"],
	["2027-03-26", null, "Karfreitag", ""],
	["2027-03-29", null, "Ostermontag", ""],
	["2027-03-29", null, "Stufenhöck 19:30 Uhr", "StL, L"],
	['month', "April"],
	["2027-04-02", null, "Materialbestellung im Pfadiheim 17.00-19.00 Uhr", "Alle Interessierten"],
	["2027-04-03", null, "Aktivität", "L, PI, P, W"],
	["2027-04-03", null, "Materialbestellung im Pfadiheim 16:00-18:00 Uhr", "Alle Interessierten"],
	["2027-04-15", null, "Plauschabend Pfadi / Wölfe / Biber", "L, PI, P, W, B"],
	["2027-04-17", null, "PKZ Roveranlass", "Interessierte L"],
	["2027-04-17", "2027-05-02", "Frühlingsferien", ""],
	['month', "Mai"],
	["2027-05-01", null, "Pfadiheim Putztag", "AL, StL, L"],
	["2027-05-01", null, "PKZ Roverball", "Interessierte L, PI"],
	["2027-05-06", "2027-05-09", "Auffahrtsferien", ""],
	["2027-05-05", "2027-05-08", "AULA Pfadi", "PL, PI, P"],
	["2027-05-06", "2027-05-08", "AULA Wölfe", "WL, W"],
	["2027-05-09", null, "Muttertag", ""],
	["2027-05-14", null, "GV Pfadi Hü 19:00 Uhr", "AL, StL, L, PI, ER, Präs, Interessierte E"],
	["2027-05-17", null, "AL-Höck & Stufenhöck 19.30 Uhr", "AL, StL, L, ER, Präs"],
	["2027-05-17", null, "Pfingstmontag", ""],
	["2027-05-22", null, "Aktivität", "L, PI, P, W, B"],
	["2027-05-22", null, "Tag der guten Tat", ""],
	["2027-05-24", null, "ER-Höck", "AL, StL, L, ER, Präs"],
	["2027-05-27", null, "Fronleichnam", ""],
	["2027-05-29", "2027-05-30", "Siechä Marsch", "Interessierte L, PI"],
	["2027-05-31", null, "Stufenhöck 19:30 Uhr", "StL, L"],
	['month', "Juni"],
	["2027-06-03", null, "PKZ AL-Höck", "AL"],
	["2027-06-05", null, "Aktivität", "L, PI, P, W"],
	["2027-06-06", null, "Vatertag", ""],
	["2027-06-12", "2027-06-13", "SAC-Weekend", "L"],
	["2027-06-14", null, "AL-Höck & Stufenhöck 19.30 Uhr", "AL, StL, L, ER, Präs"],
	["2027-06-19", null, "Aktivität (Fototermin)", "L, PI, P, W"],
	["2027-06-19", "2027-06-20", "Biberweekend", "BL, B"],
	["2027-06-19", null, "Repair Café", "Eingeteilte L"],
	["2027-06-21", null, "Asola Höck 19:30 Uhr", "L"],
	["2027-06-30", null, "Lastwagen einladen", "PL"],
	['month', "Juli"],
	["2027-07-01", "2027-07-03", "Vorlager", "PL, Interessierte L"],
	["2027-07-03", "2027-08-15", "Sommerferien", ""],
	["2027-07-03", "2027-07-16", "SOLA Pfadi", "PL, PI, P"],
	["2027-07-08", "2027-07-16", "SOLA Wölfe", "WL, W"],
	["2027-07-17", null, "SOLA-Essen", "L"],
	['month', "August"],
	["2027-08-15", null, "Gufè Abgabetermin", "AL, StL, L, Präs"],
	["2027-08-15", null, "Mariä Himmelfahrt", ""],
	["2027-08-21", "2027-08-22", "Neupfaderweekend", "L, Altwölfe"],
	["2027-08-23", null, "AL-Höck & Stufenhöck 19.30 Uhr", "AL, StL, L, ER, Präs"],
	["2027-08-27", null, "evtl. Wolfswerbung", "WL"],
	["2027-08-27", "2027-08-29", "PBS Roverchallange", "Interessierte L"],
	["2027-08-28", null, "Aktivität / Übertritt", "L, PI, P, W, B"],
	['month', "September"],
	["2027-09-03", "2027-09-05", "PFF", "AL, StL, L, Präs"],
	["2027-09-03", null, "evtl. Wolfswerbung", "WL"],
	["2027-09-06", null, "Stufenhöck 19:30 Uhr", "StL, L"],
	["2027-09-09", null, "SOLA Rückblick aufstellen", "AL, StL, L"],
	["2027-09-10", null, "SOLA Rückblick", "Alle"],
	["2027-09-11", null, "PKZ Schnupperaktivität", "L, PI, P, W, B"],
	["2027-09-11", null, "Elternnachmittag Wölfe/Pfadi/Biber?", "StL, L, E"],
	["2027-09-20", null, "AL-Höck & Stufenhöck 19.30 Uhr", "AL, StL, L, ER, Präs"],
	["2027-09-24", null, "Materialbestellung im Pfadiheim 17.00-19.00 Uhr", "Alle Interessierten"],
	["2027-09-25", null, "Aktivität KaTa", "L, PI, P, W"],
	["2027-09-25", null, "Materialbestellung im Pfadiheim 16:00-18:00 Uhr", "Alle Interessierten"],
	['month', "Oktober"],
	["2027-10-01", null, "Dankesessen Pfarrei", "Interessierte L"],
	["2027-10-02", "2027-10-17", "Herbstferien", ""],
	["2027-10-02", null, "Pfadiheim Putztag", "AL, StL, L"],
	["2027-10-07", null, "Plauschabend Wölfe / Pfadi", "PL, PI, P"],
	["2027-10-18", null, "Stufenhöck 19:30 Uhr", "StL, L"],
	["2027-10-22", null, "PKZ Dog Turnier", "Interessierte L"],
	["2027-10-23", null, "Aktivität", "L, PI, P, W, B"],
	["2027-10-30", "2027-10-31", "Leiterweekend", "AL, StL, L, Präs"],
	["2027-10-31", null, "Halloween", ""],
	['month', "November"],
	["2027-11-01", null, "Stufenhöck 19:30 Uhr", "StL, L"],
	["2027-11-01", null, "Allerheiligen", ""],
	["2027-11-05", null, "Stulei Fondue", "Interessierte StL"],
	["2027-11-06", null, "Aktivität", "L, PI, P, W"],
	["2027-11-08", null, "ER-Höck", "AL, StL, ER, Präs"],
	["2027-11-13", null, "Repair Café", "Eingeteilte L"],
	["2027-11-15", null, "AL-Höck & Stufenhöck 19.30 Uhr", "AL, StL, L, ER, Präs"],
	["2027-11-20", null, "Aktivität", "L, PI, P, B"],
	["2027-11-20", "2027-11-21", "Meuteweekend", "WL, W"],
	["2027-11-20", null, "PKZ BKAP", "Interessierte L"],
	["2027-11-20", null, "DV PKZ", "AL, StL"],
	["2027-11-20", null, "PKZ AL Höck", "AL"],
	["2027-11-26", null, "Weihnachtsmarkt", "Eingeteilte L"],
	['month', "Dezember"],
	["2027-12-02", null, "Iffelen- und Chlausumzug", "L, PI, P"],
	["2027-12-05", null, "Märlisunntig", "Eingeteilte L"],
	["2027-12-06", null, "AL-Höck & Stufenhöck 19.30 Uhr", "AL, StL, L, ER, Präs"],
	["2027-12-11", null, "Aktivität Waldweihnachten", "L, PI, P, W, B"],
	["2027-12-07", null, "Chlauschegeln", "AL, StL, L, ER, Präs"],
	["2027-12-08", null, "Mariä Empfängnis", ""],
	["2027-12-23", "2028-01-03", "Weihnachtsferien", ""],
	['month', "LEGENDE:"],
];

const WEEKDAYS = ['So', 'Mo', 'Di', 'Mi', 'Do', 'Fr', 'Sa'];

function serial(iso: string): number {
	const [y, m, d] = iso.split('-').map(Number);
	return (Date.UTC(y, m - 1, d) - Date.UTC(1899, 11, 30)) / 86_400_000;
}

function weekday(iso: string): string {
	const [y, m, d] = iso.split('-').map(Number);
	return WEEKDAYS[new Date(Date.UTC(y, m - 1, d)).getUTCDay()];
}

function escapeXml(text: string): string {
	return text.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
}

/** Builds the fixture as .xlsx bytes; `rows` defaults to the full 2027 list. */
export function buildDatenlisteWorkbook(rows: FixtureRow[] = DATENLISTE_2027_ROWS, title = 'Datenliste 2027 - Pfadi Hü'): Uint8Array {
	const shared: string[] = [];
	const sharedIndex = (text: string) => {
		let index = shared.indexOf(text);
		if (index < 0) index = shared.push(text) - 1;
		return index;
	};
	const sheetRows: string[] = [];
	const str = (ref: string, text: string) => `<c r="${ref}" t="s"><v>${sharedIndex(text)}</v></c>`;
	const formula = (ref: string, text: string, source: string) =>
		`<c r="${ref}" t="str"><f>TEXT(${source},"[$-407]DDD")</f><v>${escapeXml(text)}</v></c>`;
	const date = (ref: string, iso: string) => `<c r="${ref}" s="1"><v>${serial(iso)}</v></c>`;

	sheetRows.push(`<row r="2">${str('A2', title)}</row>`);
	sheetRows.push(`<row r="3"><c r="A3" t="inlineStr"><is><t>Version: 24.11.2026</t></is></c></row>`);
	sheetRows.push(`<row r="5">${str('A5', 'Termin')}${str('G5', 'Aktivität')}${str('H5', 'Wer?')}</row>`);
	let r = 7;
	for (const row of rows) {
		if (row[0] === 'month') {
			sheetRows.push(`<row r="${r}">${str(`A${r}`, (row as MonthRow)[1])}</row>`);
			r += 2;
			continue;
		}
		const [start, end, activity, wer] = row as DateRow;
		let cells = formula(`A${r}`, weekday(start), `D${r}`);
		if (end) cells += str(`B${r}`, '-') + formula(`C${r}`, weekday(end), `F${r}`);
		cells += date(`D${r}`, start);
		if (end) cells += str(`E${r}`, '-') + date(`F${r}`, end);
		cells += str(`G${r}`, activity);
		if (wer) cells += str(`H${r}`, wer);
		sheetRows.push(`<row r="${r}">${cells}</row>`);
		r += 1;
	}
	r += 2;
	sheetRows.push(`<row r="${r}">${str(`A${r}`, 'LEGENDE:')}</row>`);
	sheetRows.push(`<row r="${r + 2}">${str(`G${r + 2}`, 'Aktivität nach der Legende')}${date(`D${r + 2}`, '2027-12-31')}</row>`);

	const sheet = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>${sheetRows.join('')}</sheetData></worksheet>`;
	const sharedXml = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<sst xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" count="${shared.length}" uniqueCount="${shared.length}">${shared
		.map((text) => `<si><t xml:space="preserve">${escapeXml(text)}</t></si>`)
		.join('')}</sst>`;
	const workbook = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><workbookPr/><sheets><sheet name="Daten" sheetId="1" r:id="rId1"/></sheets></workbook>`;
	const rels = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/></Relationships>`;
	return zipSync({
		'[Content_Types].xml': strToU8('<?xml version="1.0" encoding="UTF-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"/>'),
		'xl/workbook.xml': strToU8(workbook),
		'xl/_rels/workbook.xml.rels': strToU8(rels),
		'xl/sharedStrings.xml': strToU8(sharedXml),
		'xl/worksheets/sheet1.xml': strToU8(sheet),
	});
}
