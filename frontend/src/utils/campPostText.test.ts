import { describe, expect, it } from 'vitest';
import { formatPostStamp, formatPostText, postCoverId } from './campPostText';

describe('formatPostText', () => {
	it('escapes HTML and keeps bold, italic and line breaks', () => {
		expect(formatPostText('<b>x</b> **Standort:** Insel\n*[Protokoll beendet.]*')).toBe(
			'&lt;b&gt;x&lt;/b&gt; <strong>Standort:</strong> Insel<br><em>[Protokoll beendet.]</em>',
		);
	});

	it('leaves single stars and emojis alone', () => {
		expect(formatPostText('5 * 3 = 15 🙂')).toBe('5 * 3 = 15 🙂');
	});
});

describe('postCoverId', () => {
	it('takes the first existing image of the blocks', () => {
		const post = {
			blocks: [
				{ type: 'paragraph' as const, text: 'x' },
				{ type: 'images' as const, image_ids: ['gone', 'b', 'c'] },
			],
			images: [{ id: 'c', filename: 'c.png' }, { id: 'b', filename: 'b.png' }],
		};
		expect(postCoverId(post)).toBe('b');
		expect(postCoverId({ blocks: [], images: [] })).toBeNull();
	});
});

describe('formatPostStamp', () => {
	it('writes the date like the website', () => {
		expect(formatPostStamp(new Date(2026, 6, 15, 21, 58).toISOString())).toBe('15. Juli um 21:58 Uhr');
	});
});
