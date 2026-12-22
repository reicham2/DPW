// @vitest-environment jsdom
import { describe, expect, it } from 'vitest';
import { blockToHtml, captionStats, defaultScheduleInput, formatCaption, formatPostStamp, formatPostText, isEmptyHtml, postCoverId, sanitizePostHtml, toLocalInputValue } from './campPostText';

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

describe('sanitizePostHtml', () => {
	it('keeps editor formatting and drops scripts, styles and unsafe links', () => {
		const out = sanitizePostHtml('<h3>Logbuch</h3><p style="color:red" onclick="x()"><b>A</b><script>alert(1)</script><a href="javascript:x">l</a><img src=x></p>');
		expect(out).toBe('<h3>Logbuch</h3><p><b>A</b><a>l</a></p>');
		expect(isEmptyHtml('<p><br></p>')).toBe(true);
		expect(isEmptyHtml('<p>Hallo</p>')).toBe(false);
	});

	it('converts older plain-text blocks', () => {
		expect(blockToHtml({ type: 'list', items: ['**Standort:** See'] })).toBe('<ul><li><strong>Standort:</strong> See</li></ul>');
		expect(blockToHtml({ type: 'heading', text: '<x>' })).toBe('<h3>&lt;x&gt;</h3>');
	});
});

describe('Instagram caption', () => {
	it('counts characters and hashtags and highlights tags', () => {
		expect(captionStats('Tag 1 🏕️ #pfadi #lager')).toEqual({ chars: 22, hashtags: 2 });
		expect(formatCaption('Hallo <b>\n#pfadi @hü')).toBe('Hallo &lt;b&gt;<br><span class="insta-tag">#pfadi</span> <span class="insta-tag">@hü</span>');
	});
});

describe('scheduled publication input', () => {
	it('round-trips the local time of a datetime-local input', () => {
		const local = '2027-07-17T20:30';
		expect(toLocalInputValue(new Date(local).toISOString())).toBe(local);
		expect(toLocalInputValue('kein Datum')).toBe('');
	});
	it('suggests the next full hour at least 30 minutes ahead', () => {
		expect(defaultScheduleInput(new Date('2027-07-17T10:10'))).toBe('2027-07-17T11:00');
		expect(defaultScheduleInput(new Date('2027-07-17T10:45'))).toBe('2027-07-17T12:00');
	});
});
