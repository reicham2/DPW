import DOMPurify from 'dompurify';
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
export function postCoverId(post: Pick<CampPost, 'blocks' | 'images' | 'cover_image_id'>): string | null {
	const known = new Set(post.images.map((i) => i.id));
	if (post.cover_image_id && known.has(post.cover_image_id)) return post.cover_image_id;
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

/** Tags the Lagerdraht editor produces; everything else is dropped. */
const POST_TAGS = ['p', 'div', 'br', 'b', 'strong', 'i', 'em', 'u', 'h3', 'blockquote', 'ul', 'ol', 'li', 'a'];

/** Sanitizes Lagerdraht rich text for storage and v-html. */
export function sanitizePostHtml(html: string): string {
	return String(
		DOMPurify.sanitize(html, {
			ALLOWED_TAGS: POST_TAGS,
			ALLOWED_ATTR: ['href'],
			ALLOWED_URI_REGEXP: /^(?:https?:|mailto:)/i,
		}),
	);
}

/** True if rich text has no visible text. */
export function isEmptyHtml(html: string): boolean {
	const el = document.createElement('div');
	el.innerHTML = sanitizePostHtml(html);
	return !el.textContent?.trim();
}

/** Converts older plain-text blocks to rich text for the editor. */
export function blockToHtml(block: CampPostBlock): string {
	switch (block.type) {
		case 'text':
			return sanitizePostHtml(block.html);
		case 'heading':
			return `<h3>${escapeHtml(block.text)}</h3>`;
		case 'quote':
			return `<blockquote>${formatPostText(block.text)}</blockquote>`;
		case 'paragraph':
			return `<p>${formatPostText(block.text)}</p>`;
		case 'list':
			return `<ul>${block.items.map((i) => `<li>${formatPostText(i)}</li>`).join('')}</ul>`;
		default:
			return '';
	}
}

/** Instagram limits for a caption. */
export const CAPTION_MAX = 2200;
export const HASHTAG_MAX = 30;
export const INSTAGRAM_IMAGES_MAX = 10;

export function captionStats(caption: string): { chars: number; hashtags: number } {
	return { chars: Array.from(caption).length, hashtags: (caption.match(/#/g) ?? []).length };
}

/** Caption for display: escaped, line breaks kept, #hashtags and @mentions highlighted. */
export function formatCaption(caption: string): string {
	return escapeHtml(caption)
		.replace(/(^|\s)([#@][\p{L}\p{N}_.]+)/gu, '$1<span class="insta-tag">$2</span>')
		.replace(/\n/g, '<br>');
}

/** Caption text of an Instagram post (its paragraph block). */
export function postCaption(post: Pick<CampPost, 'blocks'>): string {
	const b = post.blocks.find((x) => x.type === 'paragraph');
	return b && b.type === 'paragraph' ? b.text : '';
}

/** ISO time → value for <input type="datetime-local"> in the browser's time zone. */
export function toLocalInputValue(iso: string): string {
	const d = new Date(iso);
	if (Number.isNaN(d.getTime())) return '';
	const pad = (n: number) => String(n).padStart(2, '0');
	return `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())}T${pad(d.getHours())}:${pad(d.getMinutes())}`;
}

/** Suggested time for a scheduled publication: the next full hour, at least 30 minutes ahead. */
export function defaultScheduleInput(now: Date = new Date()): string {
	const d = new Date(now.getTime() + 30 * 60000);
	d.setMinutes(0, 0, 0);
	d.setHours(d.getHours() + 1);
	return toLocalInputValue(d.toISOString());
}
