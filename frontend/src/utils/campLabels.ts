import type { CampNumberingStyle, CampRole } from '../types';

export const CAMP_ROLE_LABELS: Record<CampRole, string> = {
	manager: 'Lagerleitung',
	member: 'Leiter*in',
	guest: 'Gast (nur lesen)',
};

export function campRoleLabel(role: string): string {
	return CAMP_ROLE_LABELS[role as CampRole] ?? role;
}

export const NUMBERING_STYLE_LABELS: Record<CampNumberingStyle, string> = {
	'1': '1, 2, 3',
	a: 'a, b, c',
	A: 'A, B, C',
	i: 'i, ii, iii',
	I: 'I, II, III',
	'-': 'Keine Nummer',
};

/** Readable text colour (black/white) on a category colour. */
export function contrastText(hex: string): string {
	const m = /^#?([0-9a-f]{6})$/i.exec(hex);
	if (!m) return '#111827';
	const n = parseInt(m[1], 16);
	const r = (n >> 16) & 255;
	const g = (n >> 8) & 255;
	const b = n & 255;
	return (r * 299 + g * 587 + b * 114) / 1000 > 150 ? '#111827' : '#ffffff';
}
