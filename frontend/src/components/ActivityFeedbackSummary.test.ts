// @vitest-environment jsdom
import { flushPromises, mount } from '@vue/test-utils';
import { beforeEach, describe, expect, it, vi } from 'vitest';
import type { Activity } from '../types';

const mocks = vi.hoisted(() => ({ apiFetch: vi.fn() }));
vi.mock('../composables/useApi', () => ({
	apiFetch: mocks.apiFetch,
	formatApiError: (error: unknown) => error instanceof Error ? error.message : String(error),
}));

import ActivityFeedbackSummary from './ActivityFeedbackSummary.vue';
import { feedbackSummaryMarkdown } from '../composables/useFeedbackSummary';

const activities = [
	{ id: 'one', title: 'Ausflug', date: '2026-01-01' },
	{ id: 'two', title: 'Lager', date: '2026-01-02' },
] as Activity[];
const feedback = {
	author: 'Leitung', rating: 0, positive: 'Gut\n# Überschrift', improvements: '',
	action_items: 'Mehr Zeit', notes: '<script>Text</script>',
};

describe('ActivityFeedbackSummary', () => {
	beforeEach(() => {
		mocks.apiFetch.mockReset();
		mocks.apiFetch.mockImplementation(async (url: string) => new Response(JSON.stringify({
			feedback: url.includes('/one/') ? [feedback] : [],
		})));
	});

	it('loads all filtered activities, displays named feedback and invalidates results on filter changes', async () => {
		const wrapper = mount(ActivityFeedbackSummary, { props: { activities } });
		await wrapper.get('.btn-primary').trigger('click');
		await flushPromises();
		expect(mocks.apiFetch).toHaveBeenCalledTimes(2);
		expect(wrapper.text()).toContain('Leitung · 0/10');
		expect(wrapper.text()).toContain('Keine Rückmeldungen.');
		expect(wrapper.text()).toContain('<script>Text</script>');
		expect(wrapper.find('script').exists()).toBe(false);
		await wrapper.setProps({ activities: [activities[1]] });
		expect(wrapper.find('.results').exists()).toBe(false);
		expect(wrapper.find('.btn-secondary').exists()).toBe(false);
	});

	it('loads only manually selected activities and clears results on errors', async () => {
		const wrapper = mount(ActivityFeedbackSummary, { props: { activities } });
		await wrapper.findAll('input[type=radio]')[1].setValue();
		await wrapper.findAll('input[type=checkbox]')[1].setValue(true);
		await wrapper.get('.btn-primary').trigger('click');
		await flushPromises();
		expect(mocks.apiFetch).toHaveBeenCalledTimes(1);
		expect(mocks.apiFetch).toHaveBeenCalledWith('/api/activities/two/evaluation');
		expect(wrapper.text()).toContain('Keine Rückmeldungen.');
		mocks.apiFetch.mockResolvedValueOnce(new Response('Keine Berechtigung', { status: 403 }));
		await wrapper.get('.btn-primary').trigger('click');
		await flushPromises();
		expect(wrapper.text()).toContain('Keine Berechtigung');
		expect(wrapper.find('.results').exists()).toBe(false);
		expect(wrapper.find('.btn-secondary').exists()).toBe(false);
	});

	it('discards an in-flight result if the filtered selection changes', async () => {
		let resolveRequest!: (response: Response) => void;
		mocks.apiFetch.mockImplementationOnce(() => new Promise<Response>((resolve) => { resolveRequest = resolve; }));
		const wrapper = mount(ActivityFeedbackSummary, { props: { activities: [activities[0]] } });
		await wrapper.get('.btn-primary').trigger('click');
		await wrapper.setProps({ activities: [activities[1]] });
		resolveRequest(new Response(JSON.stringify({ feedback: [feedback] })));
		await flushPromises();
		expect(wrapper.find('.results').exists()).toBe(false);
		expect(wrapper.find('.btn-secondary').exists()).toBe(false);
	});

	it('keeps multiline feedback and names in a safe readable Markdown export', () => {
		const markdown = feedbackSummaryMarkdown([
			{ activity: activities[0], feedback: [feedback] },
			{ activity: activities[1], feedback: [] },
		]);
		expect(markdown).toContain('## Ausflug (2026-01-01)');
		expect(markdown).toContain('### Leitung');
		expect(markdown).toContain('Bewertung: 0/10');
		expect(markdown).toContain('> Gut\n> \\# Überschrift');
		expect(markdown).toContain('&lt;script&gt;Text&lt;/script&gt;');
		expect(markdown).toContain('Keine Rückmeldungen.');
	});

	it('downloads the loaded summary as a Markdown file', async () => {
		const createObjectURL = vi.fn(() => 'blob:feedback');
		const revokeObjectURL = vi.fn();
		vi.stubGlobal('URL', { createObjectURL, revokeObjectURL });
		const click = vi.spyOn(HTMLAnchorElement.prototype, 'click').mockImplementation(() => {});
		try {
			const wrapper = mount(ActivityFeedbackSummary, { props: { activities: [activities[0]] } });
			await wrapper.get('.btn-primary').trigger('click');
			await flushPromises();
			await wrapper.get('.btn-secondary').trigger('click');
			expect(createObjectURL).toHaveBeenCalledWith(expect.objectContaining({ type: 'text/markdown;charset=utf-8' }));
			expect(click).toHaveBeenCalledOnce();
			expect(revokeObjectURL).toHaveBeenCalledWith('blob:feedback');
		} finally {
			click.mockRestore();
			vi.unstubAllGlobals();
		}
	});
});
