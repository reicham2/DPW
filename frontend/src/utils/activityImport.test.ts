import { describe, expect, it } from 'vitest';
import { strToU8, zipSync } from 'fflate';
import {
	ImportFileError,
	applyDuplicateFlags,
	buildImportPlan,
	formatImportDate,
	matchImportType,
	parseDateList,
	planCandidates,
	readFirstWorksheet,
	selectedItems,
	typesForDepartment,
	werCodes,
	type ActivityImportConfig,
} from './activityImport';
import { buildDatenlisteWorkbook } from './activityImportFixture';

const DEPARTMENTS = ['Allgemein', 'Pfadi', 'Wölfe', 'Biber'];

function defaultConfig(): ActivityImportConfig {
	return {
		legend: ['PI', 'P', 'W', 'B', 'PIL', 'PL', 'WL', 'BL', 'AL', 'StL', 'L', 'ER', 'E', 'Präs', 'APV'].map((code) => ({
			code,
			label: '',
		})),
		types: [
			{ name: 'Schnuppertag', pattern: 'Schnupper', start_time: '13:00', end_time: '16:00', enabled: true },
			{ name: 'Plauschabig', pattern: 'Plauschabend', start_time: '18:00', end_time: '21:00', enabled: true },
			{ name: 'Aktivität', pattern: 'Aktivität', start_time: '13:00', end_time: '16:00', enabled: true },
		],
		departments: [
			{ department: 'Pfadi', codes: ['P', 'PI'] },
			{ department: 'Wölfe', codes: ['W'] },
			{ department: 'Biber', codes: ['B'] },
		],
	};
}

function planFor(config = defaultConfig()) {
	const list = parseDateList(readFirstWorksheet(buildDatenlisteWorkbook()));
	return { list, plan: buildImportPlan(list, config, DEPARTMENTS) };
}

describe('readFirstWorksheet / parseDateList', () => {
	it('reads the date list layout with Excel dates, ranges and the title year', () => {
		const { list } = planFor();
		expect(list.title).toBe('Datenliste 2027 - Pfadi Hü');
		expect(list.year).toBe(2027);
		// Month rows and the row after LEGENDE are not dates of the list.
		expect(list.rows).toHaveLength(108);
		expect(list.rows[0]).toMatchObject({ date: '2027-01-09', endDate: null, title: 'Sternsingen', wer: 'L, PI, P, W' });
		expect(list.rows.find((r) => r.title === 'Weihnachtsferien')).toMatchObject({
			date: '2027-12-23',
			endDate: '2028-01-03',
		});
		expect(list.rows.some((r) => r.title.includes('nach der Legende'))).toBe(false);
	});

	it('accepts typed DD.MM dates and uses the given year for them', () => {
		const sheet = {
			name: 'Daten',
			date1904: false,
			rows: [
				['Datenliste 2028'],
				['Termin', null, 'Aktivität', 'Wer?'],
				['Sa 08.01', null, 'Aktivität', 'P'],
				['Sa', 15.01, 'Aktivität', 'P'],
				['Fr - So 20.10. - 22.10.2028', null, 'Lager', 'P'],
				['31.02', null, 'Ungültig', 'P'],
			],
		};
		const list = parseDateList(sheet);
		expect(list.year).toBe(2028);
		expect(list.rows.map((r) => [r.date, r.endDate])).toEqual([
			['2028-01-08', null],
			['2028-01-15', null],
			['2028-10-20', '2028-10-22'],
		]);
		expect(parseDateList(sheet, 2030).rows[0].date).toBe('2030-01-08');
	});

	it('rejects files that are not workbooks or lack the header row', () => {
		expect(() => readFirstWorksheet(strToU8('not a zip'))).toThrow(ImportFileError);
		expect(() => readFirstWorksheet(zipSync({ 'readme.txt': strToU8('hi') }))).toThrow(/Excel-Arbeitsmappe/);
		expect(() => parseDateList({ name: 'x', date1904: false, rows: [['Titel'], ['A', 'B']] })).toThrow(/Kopfzeile/);
	});
});

describe('matching rules', () => {
	it('splits Wer? codes and uses the last word of qualified entries', () => {
		expect(werCodes('L, PI, P, W')).toEqual(['L', 'PI', 'P', 'W']);
		expect(werCodes('AL, StL, L, PI, ER, Präs,\nInteressierte E')).toEqual(['AL', 'StL', 'L', 'PI', 'ER', 'Präs', 'E']);
		expect(werCodes('')).toEqual([]);
	});

	it('matches types case-insensitively by order and ignores disabled ones', () => {
		const types = defaultConfig().types;
		expect(matchImportType('PKZ Schnupperaktivität', types)?.name).toBe('Schnuppertag');
		expect(matchImportType('AKTIVITÄT KaTa', types)?.name).toBe('Aktivität');
		expect(matchImportType('Biberweekend', types)).toBeNull();
		types[0].enabled = false;
		expect(matchImportType('PKZ Schnupperaktivität', types)?.name).toBe('Aktivität');
	});
});

describe('buildImportPlan', () => {
	it('produces the agreed 2027 table: 42 activities (Pfadi 17, Wölfe 15, Biber 10)', () => {
		const { plan } = planFor();
		const items = selectedItems(plan);
		const count = (department: string) => items.filter((i) => i.department === department).length;
		expect(items).toHaveLength(42);
		expect([count('Pfadi'), count('Wölfe'), count('Biber')]).toEqual([17, 15, 10]);
		expect(plan.rows).toHaveLength(17);
		expect(plan.skipped).toHaveLength(91);

		const table = plan.rows.map(
			(r) =>
				`${formatImportDate(r.date)} ${r.title} ${r.start_time}-${r.end_time} ${r.departments.filter((d) => d.matched).map((d) => d.department).join('/')}`,
		);
		expect(table).toEqual([
			'Sa 23.01.2027 Aktivität 13:00-16:00 Pfadi/Wölfe/Biber',
			'Do 11.02.2027 Plauschabend Wölfli / Pfadi 18:00-21:00 Pfadi/Wölfe',
			'Sa 27.02.2027 Aktivität 13:00-16:00 Pfadi/Wölfe/Biber',
			'Sa 13.03.2027 PBS Schnuppertag 13:00-16:00 Pfadi/Wölfe/Biber',
			'Sa 03.04.2027 Aktivität 13:00-16:00 Pfadi/Wölfe',
			'Do 15.04.2027 Plauschabend Pfadi / Wölfe / Biber 18:00-21:00 Pfadi/Wölfe/Biber',
			'Sa 22.05.2027 Aktivität 13:00-16:00 Pfadi/Wölfe/Biber',
			'Sa 05.06.2027 Aktivität 13:00-16:00 Pfadi/Wölfe',
			'Sa 19.06.2027 Aktivität (Fototermin) 13:00-16:00 Pfadi/Wölfe',
			'Sa 28.08.2027 Aktivität / Übertritt 13:00-16:00 Pfadi/Wölfe/Biber',
			'Sa 11.09.2027 PKZ Schnupperaktivität 13:00-16:00 Pfadi/Wölfe/Biber',
			'Sa 25.09.2027 Aktivität KaTa 13:00-16:00 Pfadi/Wölfe',
			'Do 07.10.2027 Plauschabend Wölfe / Pfadi 18:00-21:00 Pfadi',
			'Sa 23.10.2027 Aktivität 13:00-16:00 Pfadi/Wölfe/Biber',
			'Sa 06.11.2027 Aktivität 13:00-16:00 Pfadi/Wölfe',
			'Sa 20.11.2027 Aktivität 13:00-16:00 Pfadi/Biber',
			'Sa 11.12.2027 Aktivität Waldweihnachten 13:00-16:00 Pfadi/Wölfe/Biber',
		]);
		expect(plan.rows.every((r) => r.unknownCodes.length === 0)).toBe(true);
	});

	it('skips departments that do not exist and reports unknown codes', () => {
		const config = defaultConfig();
		config.legend = config.legend.filter((l) => l.code !== 'PL');
		const list = parseDateList(readFirstWorksheet(buildDatenlisteWorkbook()));
		const plan = buildImportPlan(list, config, ['Pfadi']);
		expect(new Set(selectedItems(plan).map((i) => i.department))).toEqual(new Set(['Pfadi']));
		expect(plan.rows.find((r) => r.date === '2027-10-07')?.unknownCodes).toEqual(['PL']);
	});

	it('deselects activities the server reports as existing', () => {
		const { plan } = planFor();
		// Every row offers every mapped Stufe (17 rows x 3), only those in "Wer?" are selected.
		const candidates = planCandidates(plan);
		expect(candidates).toHaveLength(51);
		applyDuplicateFlags(plan, candidates.map((_, i) => i === 0));
		expect(plan.rows[0].departments[0]).toMatchObject({ department: 'Pfadi', duplicate: true, selected: false });
		expect(selectedItems(plan)).toHaveLength(41);
		plan.rows[0].departments[1].selected = false;
		expect(selectedItems(plan)).toHaveLength(40);
	});

	it('uses a Stufe\'s own activity types instead of the defaults', () => {
		const config = defaultConfig();
		// Biber: Aktivitäten in the morning, no Plauschabende; the other Stufen keep the defaults.
		config.departments[2].types = [
			{ name: 'Biberaktivität', pattern: 'Aktivität', start_time: '09:30', end_time: '11:30', enabled: true },
		];
		expect(typesForDepartment(config, 'Biber')[0].name).toBe('Biberaktivität');
		expect(typesForDepartment(config, 'Pfadi')).toBe(config.types);
		expect(typesForDepartment(config, 'Allgemein')).toBe(config.types);

		const { plan } = planFor(config);
		const first = plan.rows.find((r) => r.date === '2027-01-23')!;
		expect(first.mixedTypes).toBe(true);
		expect(first.departments.map((d) => [d.department, d.typeName, d.start_time, d.end_time])).toEqual([
			['Pfadi', 'Aktivität', '13:00', '16:00'],
			['Wölfe', 'Aktivität', '13:00', '16:00'],
			['Biber', 'Biberaktivität', '09:30', '11:30'],
		]);
		expect(selectedItems(plan).filter((i) => i.date === '2027-01-23' && i.department === 'Biber')).toEqual([
			{ title: 'Aktivität', date: '2027-01-23', start_time: '09:30', end_time: '11:30', department: 'Biber' },
		]);
		expect(planCandidates(plan).find((i) => i.date === '2027-01-23' && i.department === 'Biber')?.start_time).toBe(
			'09:30',
		);

		// No Biber type matches "Plauschabend" or "Schnupper": Biber is not offered there.
		const plausch = plan.rows.find((r) => r.date === '2027-04-15')!;
		expect(plausch.mixedTypes).toBe(false);
		expect(plausch.departments.map((d) => d.department)).toEqual(['Pfadi', 'Wölfe']);
		expect(plan.rows.find((r) => r.date === '2027-03-13')!.departments.map((d) => d.department)).toEqual([
			'Pfadi',
			'Wölfe',
		]);
	});

	it('skips a date only when no Stufe has a matching type', () => {
		const config = defaultConfig();
		config.types = config.types.filter((t) => t.name !== 'Plauschabig');
		config.departments[1].types = [
			{ name: 'Wolfsabend', pattern: 'Plauschabend', start_time: '18:30', end_time: '20:30', enabled: true },
		];
		const { plan } = planFor(config);
		const plausch = plan.rows.find((r) => r.date === '2027-10-07')!;
		expect(plausch.departments.map((d) => [d.department, d.start_time, d.matched])).toEqual([['Wölfe', '18:30', false]]);
		expect(plan.rows.find((r) => r.date === '2027-01-23')!.departments.map((d) => d.department)).toEqual([
			'Pfadi',
			'Biber',
		]);
		expect(planFor({ ...defaultConfig(), types: [] }).plan.rows).toHaveLength(0);
	});

	it('offers Stufen not named in Wer? unselected so they can be added by hand', () => {
		const { plan } = planFor();
		const plausch = plan.rows.find((r) => r.date === '2027-10-07')!;
		expect(plausch.departments.map((d) => [d.department, d.matched, d.selected])).toEqual([
			['Pfadi', true, true],
			['Wölfe', false, false],
			['Biber', false, false],
		]);
		plausch.departments[1].selected = true;
		const items = selectedItems(plan);
		expect(items).toHaveLength(43);
		expect(items).toContainEqual({
			title: 'Plauschabend Wölfe / Pfadi',
			date: '2027-10-07',
			start_time: '18:00',
			end_time: '21:00',
			department: 'Wölfe',
		});
	});
});
