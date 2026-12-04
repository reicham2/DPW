import { unzipSync } from 'fflate';

// ── Configuration shared with the backend ───────────────────────────────────

export interface ImportLegendEntry {
	code: string;
	label: string;
}

export interface ImportType {
	name: string;
	pattern: string;
	start_time: string;
	end_time: string;
	enabled: boolean;
}

export interface ImportDepartmentCodes {
	department: string;
	codes: string[];
	/** The Stufe's own activity types; null (or missing) means it uses the default types. */
	types?: ImportType[] | null;
}

export interface ActivityImportConfig {
	legend: ImportLegendEntry[];
	/** Default types for every Stufe without its own. */
	types: ImportType[];
	departments: ImportDepartmentCodes[];
}

/** The activity types that apply to a Stufe: its own, or else the defaults. */
export function typesForDepartment(config: ActivityImportConfig, department: string): ImportType[] {
	return config.departments.find((m) => m.department === department)?.types ?? config.types;
}

export interface ActivityImportItem {
	title: string;
	date: string;
	start_time: string;
	end_time: string;
	department: string;
}

// ── Workbook reading (.xlsx / .xlsm) ────────────────────────────────────────

export type SheetValue = string | number | null;

export interface WorkbookSheet {
	name: string;
	/** rows[rowIndex][columnIndex], both zero-based; missing cells are null. */
	rows: SheetValue[][];
	/** Excel serial dates count from 1904 instead of 1900. */
	date1904: boolean;
}

export const MAX_IMPORT_FILE_BYTES = 10 * 1024 * 1024;
const MAX_UNZIPPED_ENTRY_BYTES = 50 * 1024 * 1024;

export class ImportFileError extends Error {}

function decodeXml(text: string): string {
	return text
		.replace(/&(#x[0-9a-fA-F]+|#\d+|lt|gt|amp|quot|apos);/g, (_, entity: string) => {
			if (entity[0] === '#') {
				const code =
					entity[1] === 'x' ? parseInt(entity.slice(2), 16) : parseInt(entity.slice(1), 10);
				return Number.isFinite(code) ? String.fromCodePoint(code) : '';
			}
			return { lt: '<', gt: '>', amp: '&', quot: '"', apos: "'" }[entity] ?? '';
		})
		.replace(/_x([0-9A-Fa-f]{4})_/g, (_, hex: string) => String.fromCharCode(parseInt(hex, 16)));
}

function attribute(attrs: string, name: string): string | null {
	const match = new RegExp(`(?:^|\\s)${name}="([^"]*)"`).exec(attrs);
	return match ? decodeXml(match[1]) : null;
}

/** Text of a shared string or inline string, ignoring phonetic hints. */
function richText(xml: string): string {
	const withoutPhonetics = xml.replace(/<rPh\b[\s\S]*?<\/rPh>/g, '');
	let out = '';
	const re = /<t\b[^>]*>([\s\S]*?)<\/t>|<t\b[^>]*\/>/g;
	let m: RegExpExecArray | null;
	while ((m = re.exec(withoutPhonetics))) out += decodeXml(m[1] ?? '');
	return out;
}

function columnIndex(ref: string): number {
	const letters = /^[A-Z]+/i.exec(ref)?.[0].toUpperCase() ?? '';
	let index = 0;
	for (const ch of letters) index = index * 26 + (ch.charCodeAt(0) - 64);
	return index - 1;
}

function resolvePartPath(target: string): string {
	if (target.startsWith('/')) return target.slice(1);
	const parts = `xl/${target}`.split('/');
	const out: string[] = [];
	for (const part of parts) {
		if (part === '..') out.pop();
		else if (part !== '.' && part !== '') out.push(part);
	}
	return out.join('/');
}

/** Reads the first worksheet of an Excel workbook (cached formula results included). */
export function readFirstWorksheet(data: Uint8Array): WorkbookSheet {
	if (data.byteLength > MAX_IMPORT_FILE_BYTES) {
		throw new ImportFileError('Die Datei ist grösser als 10 MB.');
	}
	const decoder = new TextDecoder('utf-8');
	let files: Record<string, Uint8Array>;
	const unzipAll = (filter: (name: string) => boolean) =>
		unzipSync(data, {
			filter: (file) => {
				if (file.originalSize > MAX_UNZIPPED_ENTRY_BYTES) {
					throw new ImportFileError('Die Datei enthält zu grosse Bestandteile.');
				}
				return filter(file.name);
			},
		});
	try {
		files = unzipAll(
			(name) =>
				name === 'xl/workbook.xml' ||
				name === 'xl/_rels/workbook.xml.rels' ||
				name === 'xl/sharedStrings.xml',
		);
	} catch (e) {
		if (e instanceof ImportFileError) throw e;
		throw new ImportFileError(
			'Die Datei konnte nicht gelesen werden. Bitte eine Excel-Datei (.xlsx oder .xlsm) wählen.',
		);
	}
	const workbookXml = files['xl/workbook.xml'];
	if (!workbookXml) {
		throw new ImportFileError(
			'Die Datei ist keine Excel-Arbeitsmappe (.xlsx oder .xlsm). Ältere .xls-Dateien bitte zuerst in Excel als .xlsx speichern.',
		);
	}
	const workbook = decoder.decode(workbookXml);
	const firstSheet = /<sheet\b([^>]*)\/?>/.exec(workbook);
	if (!firstSheet) throw new ImportFileError('Die Arbeitsmappe enthält kein Tabellenblatt.');
	const sheetName = attribute(firstSheet[1], 'name') ?? '';
	const relId = attribute(firstSheet[1], 'r:id');
	const date1904Attr = /<workbookPr\b([^>]*)>/.exec(workbook);
	const date1904Value = date1904Attr ? attribute(date1904Attr[1], 'date1904') : null;
	const date1904 = date1904Value === '1' || date1904Value === 'true';

	let sheetPath = 'xl/worksheets/sheet1.xml';
	const relsXml = files['xl/_rels/workbook.xml.rels'];
	if (relId && relsXml) {
		const rels = decoder.decode(relsXml);
		const relRe = /<Relationship\b([^>]*)\/?>/g;
		let m: RegExpExecArray | null;
		while ((m = relRe.exec(rels))) {
			if (attribute(m[1], 'Id') === relId) {
				const target = attribute(m[1], 'Target');
				if (target) sheetPath = resolvePartPath(target);
			}
		}
	}

	const sharedStrings: string[] = [];
	const sharedXml = files['xl/sharedStrings.xml'];
	if (sharedXml) {
		const re = /<si\b[^>]*>([\s\S]*?)<\/si>|<si\b[^>]*\/>/g;
		const text = decoder.decode(sharedXml);
		let m: RegExpExecArray | null;
		while ((m = re.exec(text))) sharedStrings.push(richText(m[1] ?? ''));
	}

	const sheetFiles = unzipAll((name) => name === sheetPath);
	const sheetXml = sheetFiles[sheetPath];
	if (!sheetXml) throw new ImportFileError('Das erste Tabellenblatt wurde nicht gefunden.');
	const sheet = decoder.decode(sheetXml);

	const rows: SheetValue[][] = [];
	const cellRe = /<c\b([^>]*?)(?:\/>|>([\s\S]*?)<\/c>)/g;
	let m: RegExpExecArray | null;
	while ((m = cellRe.exec(sheet))) {
		const attrs = m[1];
		const body = m[2] ?? '';
		const ref = attribute(attrs, 'r');
		if (!ref) continue;
		const row = Number(/\d+/.exec(ref)?.[0] ?? '0') - 1;
		const col = columnIndex(ref);
		if (row < 0 || col < 0) continue;
		const type = attribute(attrs, 't') ?? 'n';
		const raw = /<v\b[^>]*>([\s\S]*?)<\/v>/.exec(body)?.[1];
		let value: SheetValue = null;
		if (type === 's') value = raw !== undefined ? (sharedStrings[Number(raw)] ?? null) : null;
		else if (type === 'inlineStr') value = richText(/<is\b[^>]*>([\s\S]*?)<\/is>/.exec(body)?.[1] ?? '');
		else if (type === 'str' || type === 'e') value = raw !== undefined ? decodeXml(raw) : null;
		else if (type === 'b') value = raw === '1' ? 'TRUE' : raw === '0' ? 'FALSE' : null;
		else if (raw !== undefined && raw.trim() !== '') {
			const num = Number(raw);
			value = Number.isFinite(num) ? num : decodeXml(raw);
		}
		if (value === null || value === '') continue;
		while (rows.length <= row) rows.push([]);
		const cells = rows[row];
		while (cells.length <= col) cells.push(null);
		cells[col] = value;
	}
	return { name: sheetName, rows, date1904 };
}

// ── Date list parsing ───────────────────────────────────────────────────────

export interface DateListRow {
	/** One-based row number as shown in Excel. */
	rowNumber: number;
	date: string;
	endDate: string | null;
	title: string;
	wer: string;
}

export interface DateList {
	title: string;
	year: number | null;
	rows: DateListRow[];
}

function normalizeSpaces(value: string): string {
	return value.replace(/\s+/g, ' ').trim();
}

function cellText(value: SheetValue | undefined): string {
	if (value === null || value === undefined) return '';
	return normalizeSpaces(String(value));
}

function fold(value: string): string {
	return value.normalize('NFC').toLocaleLowerCase('de-CH');
}

function pad(n: number): string {
	return String(n).padStart(2, '0');
}

function isoDate(year: number, month: number, day: number): string | null {
	if (year < 2000 || year > 2100 || month < 1 || month > 12 || day < 1) return null;
	const d = new Date(Date.UTC(year, month - 1, day));
	if (d.getUTCMonth() !== month - 1 || d.getUTCDate() !== day) return null;
	return `${year}-${pad(month)}-${pad(day)}`;
}

function serialToIso(serial: number, date1904: boolean): string | null {
	const base = date1904 ? Date.UTC(1904, 0, 1) : Date.UTC(1899, 11, 30);
	const d = new Date(base + Math.floor(serial) * 86_400_000);
	return isoDate(d.getUTCFullYear(), d.getUTCMonth() + 1, d.getUTCDate());
}

/** Dates found in a "Termin" cell: Excel dates, "09.01", "9.1.27" or "06.02 - 21.02". */
function datesInCell(value: SheetValue, fallbackYear: number | null, date1904: boolean): string[] {
	if (typeof value === 'number') {
		// Real Excel dates are serial numbers; a plain number like 9.01 was typed as DD.MM.
		if (value >= 367) {
			const iso = serialToIso(value, date1904);
			return iso ? [iso] : [];
		}
		if (value <= 0 || fallbackYear === null) return [];
		const day = Math.floor(value);
		const month = Math.round((value - day) * 100);
		const iso = isoDate(fallbackYear, month, day);
		return iso ? [iso] : [];
	}
	if (typeof value !== 'string') return [];
	const out: string[] = [];
	const re = /(?<!\d)(\d{1,2})\.(\d{1,2})\.?(\d{4}|\d{2}(?!\d))?/g;
	let m: RegExpExecArray | null;
	while ((m = re.exec(value))) {
		let year = m[3] ? Number(m[3]) : fallbackYear;
		if (year !== null && year < 100) year += 2000;
		if (year === null) continue;
		const iso = isoDate(year, Number(m[2]), Number(m[1]));
		if (iso) out.push(iso);
	}
	return out;
}

/**
 * Turns the first sheet of the annual "Datenliste" into dated rows. Columns are found
 * by their header ("Termin", "Aktivität", "Wer?"); month separators, empty rows and
 * everything from the "LEGENDE" row on are skipped.
 */
export function parseDateList(sheet: WorkbookSheet, fallbackYear: number | null = null): DateList {
	let headerRow = -1;
	let terminCol = -1;
	let titleCol = -1;
	let werCol = -1;
	for (let r = 0; r < sheet.rows.length && headerRow < 0; r++) {
		const cells = sheet.rows[r] ?? [];
		let t = -1;
		let a = -1;
		let w = -1;
		cells.forEach((cell, c) => {
			const text = fold(cellText(cell));
			if (t < 0 && (text === 'termin' || text === 'datum')) t = c;
			else if (a < 0 && (text === 'aktivität' || text === 'aktivitäten' || text === 'anlass')) a = c;
			else if (w < 0 && text.startsWith('wer')) w = c;
		});
		if (a >= 0 && w >= 0) {
			headerRow = r;
			terminCol = t >= 0 ? t : 0;
			titleCol = a;
			werCol = w;
		}
	}
	if (headerRow < 0) {
		throw new ImportFileError(
			'Die Kopfzeile mit den Spalten «Termin», «Aktivität» und «Wer?» wurde nicht gefunden.',
		);
	}

	let title = '';
	let year: number | null = null;
	for (let r = 0; r < headerRow; r++) {
		for (const cell of sheet.rows[r] ?? []) {
			const text = cellText(cell);
			if (!text) continue;
			const found = /\b(20\d{2})\b/.exec(text);
			if (found && year === null) {
				year = Number(found[1]);
				title = text;
			} else if (!title) {
				title = text;
			}
		}
	}
	const yearForTextDates = fallbackYear ?? year;

	const firstDateCol = Math.min(terminCol, titleCol);
	const lastDateCol = Math.max(terminCol, titleCol);
	const rows: DateListRow[] = [];
	for (let r = headerRow + 1; r < sheet.rows.length; r++) {
		const cells = sheet.rows[r] ?? [];
		if (cells.some((cell) => fold(cellText(cell)).startsWith('legende'))) break;
		const rowTitle = cellText(cells[titleCol]);
		if (!rowTitle) continue;
		const dates: string[] = [];
		for (let c = firstDateCol; c < lastDateCol; c++) {
			const cell = cells[c];
			if (cell !== null && cell !== undefined) dates.push(...datesInCell(cell, yearForTextDates, sheet.date1904));
		}
		if (dates.length === 0) continue;
		rows.push({
			rowNumber: r + 1,
			date: dates[0],
			endDate: dates.length > 1 && dates[dates.length - 1] !== dates[0] ? dates[dates.length - 1] : null,
			title: rowTitle,
			wer: cellText(cells[werCol]),
		});
	}
	return { title, year, rows };
}

// ── Matching rules ──────────────────────────────────────────────────────────

/**
 * Codes listed in a "Wer?" cell. Entries are separated by commas, semicolons or line
 * breaks; a qualified entry such as "Interessierte L" counts as its last word ("L").
 */
export function werCodes(wer: string): string[] {
	const out: string[] = [];
	for (const part of wer.split(/[,;\n]+/)) {
		const words = normalizeSpaces(part).split(' ').filter(Boolean);
		const code = words[words.length - 1];
		if (code && !out.includes(code)) out.push(code);
	}
	return out;
}

function hasCode(codes: string[], code: string): boolean {
	const wanted = fold(code);
	return codes.some((c) => fold(c) === wanted);
}

/** First enabled type (in configured order) whose search term occurs in the title, ignoring case. */
export function matchImportType(title: string, types: ImportType[]): ImportType | null {
	const haystack = fold(title);
	return (
		types.find((type) => type.enabled && type.pattern.trim() !== '' && haystack.includes(fold(type.pattern.trim()))) ??
		null
	);
}

export interface PlannedDepartment {
	department: string;
	/** The Stufe's matching activity type and its times (Stufen can have their own types). */
	typeName: string;
	start_time: string;
	end_time: string;
	/** One of the Stufe's codes is in "Wer?": selected by default. Others can be ticked by hand. */
	matched: boolean;
	/** Already exists (same Stufe, date and title); the server skips it. */
	duplicate: boolean;
	selected: boolean;
}

export interface PlannedRow {
	rowNumber: number;
	date: string;
	endDate: string | null;
	title: string;
	wer: string;
	/** Type and times of the first offered Stufe; `mixedTypes` is set when the Stufen differ. */
	typeName: string;
	start_time: string;
	end_time: string;
	mixedTypes: boolean;
	/**
	 * Every Stufe with import codes whose activity types match the title, in configured order;
	 * `matched` marks those named in "Wer?".
	 */
	departments: PlannedDepartment[];
	/** Codes in "Wer?" that are missing from the legend. */
	unknownCodes: string[];
}

export interface ImportPlan {
	rows: PlannedRow[];
	/** Dated rows that match no activity type of any Stufe. */
	skipped: DateListRow[];
}

export function buildImportPlan(list: DateList, config: ActivityImportConfig, departmentNames: string[]): ImportPlan {
	const mappings = config.departments.filter((m) => departmentNames.includes(m.department) && m.codes.length > 0);
	const legendCodes = config.legend.map((l) => l.code);
	const rows: PlannedRow[] = [];
	const skipped: DateListRow[] = [];
	for (const row of list.rows) {
		const codes = werCodes(row.wer);
		const departments: PlannedDepartment[] = [];
		for (const m of mappings) {
			const type = matchImportType(row.title, typesForDepartment(config, m.department));
			if (!type) continue;
			const matched = m.codes.some((code) => hasCode(codes, code));
			departments.push({
				department: m.department,
				typeName: type.name,
				start_time: type.start_time,
				end_time: type.end_time,
				matched,
				duplicate: false,
				selected: matched,
			});
		}
		if (departments.length === 0) {
			skipped.push(row);
			continue;
		}
		const [first] = departments;
		rows.push({
			rowNumber: row.rowNumber,
			date: row.date,
			endDate: row.endDate,
			title: row.title,
			wer: row.wer,
			typeName: first.typeName,
			start_time: first.start_time,
			end_time: first.end_time,
			mixedTypes: departments.some(
				(d) => d.typeName !== first.typeName || d.start_time !== first.start_time || d.end_time !== first.end_time,
			),
			departments,
			unknownCodes: codes.filter((code) => !hasCode(legendCodes, code)),
		});
	}
	rows.sort((a, b) => a.date.localeCompare(b.date) || a.rowNumber - b.rowNumber);
	return { rows, skipped };
}

/** Every possible activity of a plan (one per row and Stufe, selected or not), in plan order. */
export function planCandidates(plan: ImportPlan): ActivityImportItem[] {
	return plan.rows.flatMap((row) =>
		row.departments.map((d) => ({
			title: row.title,
			date: row.date,
			start_time: d.start_time,
			end_time: d.end_time,
			department: d.department,
		})),
	);
}

/** Applies the server's duplicate flags (aligned with planCandidates) and deselects existing ones. */
export function applyDuplicateFlags(plan: ImportPlan, duplicates: boolean[]): void {
	let i = 0;
	for (const row of plan.rows) {
		for (const d of row.departments) {
			d.duplicate = Boolean(duplicates[i++]);
			if (d.duplicate) d.selected = false;
		}
	}
}

/** The activities the admin left selected. */
export function selectedItems(plan: ImportPlan): ActivityImportItem[] {
	return plan.rows.flatMap((row) =>
		row.departments
			.filter((d) => d.selected && !d.duplicate)
			.map((d) => ({
				title: row.title,
				date: row.date,
				start_time: d.start_time,
				end_time: d.end_time,
				department: d.department,
			})),
	);
}

const WEEKDAYS = ['So', 'Mo', 'Di', 'Mi', 'Do', 'Fr', 'Sa'];

/** "Sa 09.01.2027" */
export function formatImportDate(iso: string): string {
	const [y, m, d] = iso.split('-').map(Number);
	const weekday = WEEKDAYS[new Date(Date.UTC(y, m - 1, d)).getUTCDay()];
	return `${weekday} ${pad(d)}.${pad(m)}.${y}`;
}
