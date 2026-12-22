import { describe, expect, it } from 'vitest';
import type { CampActivity, CampCategory, CampPeriod, CampScheduleEntry } from '../types';
import {
	campDayNumber,
	entryNumbers,
	formatClock,
	formatDayLabel,
	formatDuration,
	formatNumber,
	layoutDay,
	parseClock,
	periodDayCount,
	periodDayDate,
} from './campProgram';

const period = (id: string, start_date: string, end_date: string) =>
	({ id, camp_id: 'c', description: '', start_date, end_date }) as CampPeriod;
const category = (id: string, numbering_style: CampCategory['numbering_style']) =>
	({ id, camp_id: 'c', short: id, name: id, color: '#000000', numbering_style, position: 0 }) as CampCategory;
const activity = (id: string, category_id: string) => ({ id, category_id }) as CampActivity;
const entry = (id: string, activity_id: string, period_id: string, start_offset: number, end_offset = start_offset + 60) =>
	({ id, camp_id: 'c', activity_id, period_id, start_offset, end_offset }) as CampScheduleEntry;

describe('campProgram', () => {
	it('counts period days and dates', () => {
		expect(periodDayCount(period('p', '2027-07-10', '2027-07-16'))).toBe(7);
		expect(periodDayDate(period('p', '2027-07-31', '2027-08-02'), 1)).toBe('2027-08-01');
		expect(formatDayLabel('2027-07-10')).toBe('Sa 10.07.');
	});

	it('numbers days across periods like eCamp', () => {
		const periods = [period('main', '2027-07-13', '2027-07-22'), period('pre', '2027-05-08', '2027-05-09')];
		expect(campDayNumber(periods, 'pre', 0)).toBe(1);
		expect(campDayNumber(periods, 'main', 2)).toBe(5);
	});

	it('numbers blocks per numbering style and skips "-"', () => {
		const numbers = entryNumbers({
			periods: [period('p', '2027-07-10', '2027-07-12')],
			categories: [category('LS', '1'), category('LP', '1'), category('LA', 'A'), category('ES', '-')],
			activities: [activity('sport', 'LS'), activity('prog', 'LP'), activity('la', 'LA'), activity('eat', 'ES')],
			schedule_entries: [
				entry('e3', 'prog', 'p', 1440 + 900),
				entry('e1', 'sport', 'p', 1440 + 480),
				entry('e2', 'eat', 'p', 1440 + 720),
				entry('e4', 'la', 'p', 1440 + 780),
				entry('e5', 'sport', 'p', 600),
			],
		});
		expect(numbers.get('e5')).toBe('1.1');
		expect(numbers.get('e1')).toBe('2.1');
		expect(numbers.get('e2')).toBe('');
		expect(numbers.get('e4')).toBe('2.A');
		expect(numbers.get('e3')).toBe('2.2');
	});

	it('formats numbers, times and durations', () => {
		expect(formatNumber(4, 'i')).toBe('iv');
		expect(formatNumber(28, 'A')).toBe('AB');
		expect(formatClock(1440 + 75)).toBe('01:15');
		expect(formatDuration(90)).toBe('1 h 30 min');
		expect(parseClock('7:30')).toBe(450);
		expect(parseClock('25:00')).toBeNull();
	});

	it('lays out overlapping blocks side by side', () => {
		const laid = layoutDay([
			{ id: 'a', start: 0, end: 120 },
			{ id: 'b', start: 60, end: 90 },
			{ id: 'c', start: 200, end: 260 },
		]);
		const byId = Object.fromEntries(laid.map((l) => [l.entry.id, l]));
		expect(byId.a).toMatchObject({ column: 0, columns: 2 });
		expect(byId.b).toMatchObject({ column: 1, columns: 2 });
		expect(byId.c).toMatchObject({ column: 0, columns: 1 });
	});
});
