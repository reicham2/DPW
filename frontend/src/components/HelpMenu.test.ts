import { flushPromises, mount } from '@vue/test-utils';
import { afterEach, describe, expect, it, vi } from 'vitest';

const mocks = vi.hoisted(() => ({ startTour: vi.fn() }));

vi.mock('../composables/useAuth', async () => {
	const { ref } = await vi.importActual<typeof import('vue')>('vue');
	return { user: ref({ id: 'u1', department: 'Pfadi' }) };
});
vi.mock('../composables/useOnboarding', () => ({
	useOnboarding: () => ({ startTour: mocks.startTour }),
}));
vi.mock('../composables/usePermissions', async () => {
	const { ref } = await vi.importActual<typeof import('vue')>('vue');
	return {
		usePermissions: () => ({
			myPermissions: ref({ activity_read_scope: 'same_dept', ideenkiste_scope: 'none' }),
			readableDepts: () => ['Pfadi'],
			writableDepts: () => [],
		}),
	};
});
vi.mock('../config', () => ({ config: { WP_PUBLISHING_ENABLED: false, PUBLIC_BASE_URL: '' } }));

import HelpMenu from './HelpMenu.vue';
import { user } from '../composables/useAuth';

describe('HelpMenu', () => {
	afterEach(() => {
		mocks.startTour.mockReset();
		(user as any).value = { id: 'u1', department: 'Pfadi' };
	});

	it('offers the wiki, the whole tour and the available chapters', async () => {
		const wrapper = mount(HelpMenu, { attachTo: document.body });
		await wrapper.find('.help-menu__toggle').trigger('click');
		await flushPromises();
		expect(wrapper.find('a[href*="wiki"]').exists()).toBe(true);
		await vi.waitFor(() => expect(wrapper.findAll('.help-menu__item--sub').length).toBeGreaterThan(0));
		const labels = wrapper.findAll('.help-menu__item--sub').map((b) => b.text());
		expect(labels).toContain('Aktivitäten finden');
		expect(labels).not.toContain('Aktivität erstellen');
		expect(labels).not.toContain('Ideenkiste');

		await wrapper.findAll('button.help-menu__item')[0].trigger('click');
		expect(mocks.startTour).toHaveBeenCalledWith(null);
		expect(wrapper.find('.help-menu__dropdown').exists()).toBe(false);
		wrapper.unmount();
	});

	it('starts a single chapter', async () => {
		const wrapper = mount(HelpMenu, { attachTo: document.body });
		await wrapper.find('.help-menu__toggle').trigger('click');
		await vi.waitFor(() => expect(wrapper.findAll('.help-menu__item--sub').length).toBeGreaterThan(0));
		const stats = wrapper.findAll('.help-menu__item--sub').find((b) => b.text() === 'Statistik')!;
		await stats.trigger('click');
		expect(mocks.startTour).toHaveBeenCalledWith('stats');
		wrapper.unmount();
	});

	it('shows only the wiki link before login', async () => {
		(user as any).value = null;
		const wrapper = mount(HelpMenu, { attachTo: document.body });
		await wrapper.find('.help-menu__toggle').trigger('click');
		await flushPromises();
		expect(wrapper.find('a[href*="wiki"]').exists()).toBe(true);
		expect(wrapper.findAll('button.help-menu__item')).toHaveLength(0);
		wrapper.unmount();
	});
});
