import type {
	CampCategory,
	CampFull,
	CampNumberingStyle,
	CampPeriod,
	CampScheduleEntry,
} from '../types';

/** Pure helpers for the camp program (day numbers, block numbers, times). */

export const MINUTES_PER_DAY = 1440;

function parseDate(iso: string): Date {
	const [y, m, d] = iso.split('-').map(Number);
	return new Date(Date.UTC(y, m - 1, d, 12));
}

export function periodDayCount(period: Pick<CampPeriod, 'start_date' | 'end_date'>): number {
	const diff = (parseDate(period.end_date).getTime() - parseDate(period.start_date).getTime()) / 86400000;
	return Math.max(0, Math.round(diff) + 1);
}

/** ISO date (YYYY-MM-DD) of a day in a period. */
export function periodDayDate(period: Pick<CampPeriod, 'start_date'>, dayOffset: number): string {
	const d = parseDate(period.start_date);
	d.setUTCDate(d.getUTCDate() + dayOffset);
	return d.toISOString().slice(0, 10);
}

const WEEKDAYS = ['So', 'Mo', 'Di', 'Mi', 'Do', 'Fr', 'Sa'];

/** "Sa 15.08." */
export function formatDayLabel(isoDate: string, withYear = false): string {
	const d = parseDate(isoDate);
	const dd = String(d.getUTCDate()).padStart(2, '0');
	const mm = String(d.getUTCMonth() + 1).padStart(2, '0');
	return `${WEEKDAYS[d.getUTCDay()]} ${dd}.${mm}.${withYear ? d.getUTCFullYear() : ''}`;
}

export function formatDateRange(start: string | null, end: string | null): string {
	if (!start || !end) return '';
	const s = parseDate(start);
	const e = parseDate(end);
	const f = (d: Date, year: boolean) =>
		`${String(d.getUTCDate()).padStart(2, '0')}.${String(d.getUTCMonth() + 1).padStart(2, '0')}.${year ? d.getUTCFullYear() : ''}`;
	return start === end ? f(s, true) : `${f(s, s.getUTCFullYear() !== e.getUTCFullYear())} – ${f(e, true)}`;
}

/** "HH:MM" of an offset within its day. */
export function formatClock(offset: number): string {
	const m = ((offset % MINUTES_PER_DAY) + MINUTES_PER_DAY) % MINUTES_PER_DAY;
	return `${String(Math.floor(m / 60)).padStart(2, '0')}:${String(m % 60).padStart(2, '0')}`;
}

/** "1 h 30 min" */
export function formatDuration(minutes: number): string {
	const h = Math.floor(minutes / 60);
	const m = minutes % 60;
	if (h && m) return `${h} h ${m} min`;
	return h ? `${h} h` : `${m} min`;
}

export function parseClock(value: string): number | null {
	const match = /^(\d{1,2}):(\d{2})$/.exec(value.trim());
	if (!match) return null;
	const h = Number(match[1]);
	const m = Number(match[2]);
	if (h > 24 || m > 59 || (h === 24 && m > 0)) return null;
	return h * 60 + m;
}

export function sortedPeriods<T extends Pick<CampPeriod, 'start_date'>>(periods: T[]): T[] {
	return [...periods].sort((a, b) => a.start_date.localeCompare(b.start_date));
}

/** Day number across the whole camp (days of earlier periods are counted, like eCamp). */
export function campDayNumber(periods: CampPeriod[], periodId: string, dayOffset: number): number {
	let before = 0;
	for (const p of sortedPeriods(periods)) {
		if (p.id === periodId) return before + dayOffset + 1;
		before += periodDayCount(p);
	}
	return dayOffset + 1;
}

function toRoman(n: number): string {
	const map: [number, string][] = [
		[1000, 'M'], [900, 'CM'], [500, 'D'], [400, 'CD'], [100, 'C'], [90, 'XC'],
		[50, 'L'], [40, 'XL'], [10, 'X'], [9, 'IX'], [5, 'V'], [4, 'IV'], [1, 'I'],
	];
	let out = '';
	for (const [value, sym] of map) {
		while (n >= value) {
			out += sym;
			n -= value;
		}
	}
	return out;
}

function toLetters(n: number): string {
	let out = '';
	while (n > 0) {
		n -= 1;
		out = String.fromCharCode(65 + (n % 26)) + out;
		n = Math.floor(n / 26);
	}
	return out;
}

export function formatNumber(n: number, style: CampNumberingStyle): string {
	switch (style) {
		case '1': return String(n);
		case 'A': return toLetters(n);
		case 'a': return toLetters(n).toLowerCase();
		case 'I': return toRoman(n);
		case 'i': return toRoman(n).toLowerCase();
		default: return '';
	}
}

export function entryDayOffset(entry: Pick<CampScheduleEntry, 'start_offset'>): number {
	return Math.floor(entry.start_offset / MINUTES_PER_DAY);
}

/**
 * Block numbers like "5.1" / "5.A": day number, then a counter per numbering
 * style in start order. Categories with style "-" get no number.
 */
export function entryNumbers(
	camp: Pick<CampFull, 'periods' | 'categories' | 'activities' | 'schedule_entries'>,
): Map<string, string> {
	const categoryById = new Map<string, CampCategory>(camp.categories.map((c) => [c.id, c]));
	const activityCategory = new Map(camp.activities.map((a) => [a.id, a.category_id]));
	const byDay = new Map<string, CampScheduleEntry[]>();
	for (const e of camp.schedule_entries) {
		const key = `${e.period_id}:${entryDayOffset(e)}`;
		if (!byDay.has(key)) byDay.set(key, []);
		byDay.get(key)!.push(e);
	}
	const out = new Map<string, string>();
	for (const [key, entries] of byDay) {
		const [periodId, day] = key.split(':');
		const dayNo = campDayNumber(camp.periods, periodId, Number(day));
		const counters = new Map<string, number>();
		entries.sort((a, b) => a.start_offset - b.start_offset || b.end_offset - a.end_offset || a.id.localeCompare(b.id));
		for (const e of entries) {
			const style = categoryById.get(activityCategory.get(e.activity_id) ?? '')?.numbering_style ?? '1';
			if (style === '-') {
				out.set(e.id, '');
				continue;
			}
			const n = (counters.get(style) ?? 0) + 1;
			counters.set(style, n);
			out.set(e.id, `${dayNo}.${formatNumber(n, style)}`);
		}
	}
	return out;
}

export interface LaidOutEntry<T> {
	entry: T;
	column: number;
	columns: number;
}

/** Side-by-side columns for overlapping blocks of one day (Picasso layout). */
export function layoutDay<T extends { start: number; end: number; id: string }>(entries: T[]): LaidOutEntry<T>[] {
	const sorted = [...entries].sort((a, b) => a.start - b.start || b.end - a.end || a.id.localeCompare(b.id));
	const result: LaidOutEntry<T>[] = [];
	let cluster: LaidOutEntry<T>[] = [];
	let clusterEnd = -Infinity;
	const flush = () => {
		const columns = Math.max(1, ...cluster.map((c) => c.column + 1));
		for (const c of cluster) c.columns = columns;
		result.push(...cluster);
		cluster = [];
	};
	for (const entry of sorted) {
		if (entry.start >= clusterEnd && cluster.length) flush();
		const used = new Set(cluster.filter((c) => c.entry.end > entry.start).map((c) => c.column));
		let column = 0;
		while (used.has(column)) column++;
		cluster.push({ entry, column, columns: 1 });
		clusterEnd = Math.max(clusterEnd === -Infinity ? entry.end : clusterEnd, entry.end);
	}
	if (cluster.length) flush();
	return result;
}

/** Snaps minutes to a grid (default 15 min). */
export function snapMinutes(minutes: number, step = 15): number {
	return Math.round(minutes / step) * step;
}
