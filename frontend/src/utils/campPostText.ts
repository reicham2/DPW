import type { CampPost, CampPostBlock } from '../types';

function escapeHtml(text: string): string {
	return text
		.replace(/&/g, '&amp;')
		.replace(/</g, '&lt;')
		.replace(/>/g, '&gt;')
		.replace(/"/g, '&quot;')
		.replace(/'/g, '&#39;');
}

/**
 * Lagerdraht text: escapes everything, then allows **fett**, *kursiv* and line
 * breaks. The result is safe for v-html because no input HTML survives.
 */
export function formatPostText(text: string): string {
	return escapeHtml(text)
		.replace(/\*\*(?=\S)([\s\S]*?\S)\*\*/g, '<strong>$1</strong>')
		.replace(/(^|[^*])\*(?=\S)([^*\n]*?\S)\*(?!\*)/g, '$1<em>$2</em>')
		.replace(/\n/g, '<br>');
}

/** Image ids in the order they appear in the post. */
export function postImageIds(blocks: readonly CampPostBlock[]): string[] {
	return blocks.flatMap((b) => (b.type === 'images' ? b.image_ids : []));
}

/** First image of a post, shown as its cover in the overview. */
export function postCoverId(post: Pick<CampPost, 'blocks' | 'images'>): string | null {
	const known = new Set(post.images.map((i) => i.id));
	return postImageIds(post.blocks).find((id) => known.has(id)) ?? null;
}

const MONTHS = ['Januar', 'Februar', 'März', 'April', 'Mai', 'Juni', 'Juli', 'August', 'September', 'Oktober', 'November', 'Dezember'];

/** «15. Juli um 21:58 Uhr», like the Lagerdraht on the website. */
export function formatPostStamp(iso: string): string {
	const d = new Date(iso);
	if (Number.isNaN(d.getTime())) return '';
	const hh = String(d.getHours()).padStart(2, '0');
	const mm = String(d.getMinutes()).padStart(2, '0');
	return `${d.getDate()}. ${MONTHS[d.getMonth()]} um ${hh}:${mm} Uhr`;
}
