import { flushPromises, mount } from '@vue/test-utils';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { ref } from 'vue';

const state = vi.hoisted(() => ({}) as Record<string, any>);

vi.mock('vue-router', () => ({
	useRouter: () => ({ push: vi.fn(async () => {}) }),
	useRoute: () => ({ path: '/' }),
}));
vi.mock('../composables/useOnboarding', () => ({ useOnboarding: () => state.onboarding }));
vi.mock('../composables/useOnboardingContext', () => ({
	useOnboardingContext: () => ({ context: ref({}), isMobile: ref(false), loadContextData: vi.fn(async () => {}) }),
}));
vi.mock('../utils/onboardingSteps', () => ({
	buildTourChapters: () => [],
	joinList: (items: string[]) => items.join(', '),
	tourSteps: () => [
		{ id: 'explain', chapterTitle: 'Test', title: 'Liste', text: 'Erklärt', route: '/', targets: ['target'] },
		{ id: 'click', chapterTitle: 'Test', title: 'Knopf', text: 'Klicke', route: '/', targets: ['target'], clickToContinue: true },
		{ id: 'done', chapterTitle: 'Test', title: 'Ende', text: 'Fertig', route: '/', final: true },
	],
}));

import OnboardingTour from './OnboardingTour.vue';

describe('OnboardingTour highlight blocker', () => {
	let target: HTMLButtonElement;

	beforeEach(() => {
		state.onboarding = {
			tourActive: ref(true),
			tourChapterId: ref(null),
			tourStepIndex: ref(0),
			promptVisible: ref(false),
			startTour: vi.fn(),
			endTour: vi.fn(async () => {}),
			postponePrompt: vi.fn(),
			dismissPrompt: vi.fn(),
		};
		vi.stubGlobal('ResizeObserver', class { observe() {} disconnect() {} });
		target = document.createElement('button');
		target.dataset.tour = 'target';
		target.getBoundingClientRect = () => ({ top: 100, left: 100, bottom: 140, right: 200, width: 100, height: 40, x: 100, y: 100, toJSON() {} }) as DOMRect;
		target.scrollIntoView = () => {};
		document.body.appendChild(target);
	});

	afterEach(() => {
		target.remove();
		document.body.innerHTML = '';
		vi.unstubAllGlobals();
	});

	async function mountAt(index: number) {
		state.onboarding.tourStepIndex.value = index;
		const wrapper = mount(OnboardingTour, { attachTo: document.body });
		await vi.waitFor(() => expect(document.querySelector('.onboarding-ring')).not.toBeNull());
		await flushPromises();
		return wrapper;
	}

	it('covers the highlighted element on an explaining step', async () => {
		const wrapper = await mountAt(0);
		expect(document.querySelector('.onboarding-blocker')).not.toBeNull();
		expect(document.body.textContent).not.toContain('Klicke auf das markierte Element');
		wrapper.unmount();
	});

	it('leaves the highlighted element clickable on a click step and advances after the click', async () => {
		const wrapper = await mountAt(1);
		expect(document.querySelector('.onboarding-blocker')).toBeNull();
		expect(document.body.textContent).toContain('Klicke auf das markierte Element');
		target.click();
		await vi.waitFor(() => expect(state.onboarding.tourStepIndex.value).toBe(2));
		wrapper.unmount();
	});

	it('shows the first-login welcome as a centered dialog that can be postponed', async () => {
		state.onboarding.tourActive.value = false;
		state.onboarding.promptVisible.value = true;
		const wrapper = mount(OnboardingTour, { attachTo: document.body });
		await flushPromises();
		const backdrop = document.querySelector<HTMLElement>('.onboarding-welcome-backdrop');
		expect(backdrop?.querySelector('[role="dialog"][aria-modal="true"]')).not.toBeNull();
		expect(document.activeElement?.textContent).toContain('Tour starten');
		backdrop!.dispatchEvent(new MouseEvent('click', { bubbles: true }));
		expect(state.onboarding.postponePrompt).toHaveBeenCalled();
		wrapper.unmount();
	});
});
