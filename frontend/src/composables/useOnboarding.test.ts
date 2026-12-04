import { beforeEach, describe, expect, it, vi } from 'vitest';
import { nextTick } from 'vue';
import type { WsEvent } from '../types';

const { apiFetchMock, wsHandlers } = vi.hoisted(() => ({
	apiFetchMock: vi.fn(),
	wsHandlers: [] as Array<(event: WsEvent) => void>,
}));

vi.mock('./useApi', () => ({ apiFetch: apiFetchMock }));
vi.mock('./useWebSocket', () => ({
	wsAddGlobalHandler: (handler: (event: WsEvent) => void) => wsHandlers.push(handler),
}));
vi.mock('./useAuth', async () => {
	const { ref } = await import('vue');
	return { user: ref(null) };
});

import { user } from './useAuth';
import { useOnboarding } from './useOnboarding';

function response(data: unknown, ok = true): Response {
	return {
		ok,
		json: vi.fn().mockResolvedValue(data),
		text: vi.fn().mockResolvedValue('{"error":"Fehler"}'),
	} as unknown as Response;
}

async function login(pending: boolean, id = 'u1') {
	(user as any).value = { id, onboarding_pending: pending };
	await nextTick();
}

describe('useOnboarding', () => {
	beforeEach(async () => {
		apiFetchMock.mockReset();
		localStorage.clear();
		sessionStorage.clear();
		(user as any).value = null;
		await nextTick();
	});

	it('loads no tour UI unless the tour is pending or running', async () => {
		const o = useOnboarding();
		await login(false);
		expect(o.onboardingUiNeeded.value).toBe(false);
		o.startTour('stats');
		expect(o.onboardingUiNeeded.value).toBe(true);
	});

	it('shows the welcome card for pending users and hides it for the session on "Später"', async () => {
		const o = useOnboarding();
		await login(true);
		expect(o.promptVisible.value).toBe(true);
		o.postponePrompt();
		expect(o.promptVisible.value).toBe(false);
		expect(sessionStorage.getItem('dpw:onboarding-later')).toBe('1');
		expect(apiFetchMock).not.toHaveBeenCalled();
	});

	it('clears the pending flag when the tour ends', async () => {
		apiFetchMock.mockResolvedValue(response({ onboarding_pending: false }));
		const o = useOnboarding();
		await login(true);
		o.startTour(null);
		expect(o.promptVisible.value).toBe(false);
		await o.endTour();
		expect(apiFetchMock).toHaveBeenCalledWith('/api/me', {
			method: 'PATCH',
			body: JSON.stringify({ onboarding_pending: false }),
		});
		expect((user as any).value.onboarding_pending).toBe(false);
		expect(o.tourActive.value).toBe(false);
	});

	it('does not call the API when a restarted tour ends', async () => {
		const o = useOnboarding();
		await login(false);
		o.startTour('profile');
		await o.endTour();
		expect(apiFetchMock).not.toHaveBeenCalled();
	});

	it('resumes a running tour after reload', async () => {
		localStorage.setItem('dpw:onboarding:u2', JSON.stringify({ active: true, chapterId: 'find', stepIndex: 2 }));
		const o = useOnboarding();
		await login(false, 'u2');
		expect(o.tourActive.value).toBe(true);
		expect(o.tourChapterId.value).toBe('find');
		expect(o.tourStepIndex.value).toBe(2);
	});

	it('shows the card again when an admin assigns the tour live', async () => {
		const o = useOnboarding();
		await login(false);
		o.postponePrompt();
		wsHandlers.forEach((h) => h({ event: 'onboarding_assigned' }));
		expect(o.promptVisible.value).toBe(true);
	});

	it('assigns the tour as admin and reports API errors', async () => {
		const o = useOnboarding();
		apiFetchMock.mockResolvedValueOnce(response({ assigned: 3 }));
		await expect(o.assignOnboarding({ user_ids: ['a', 'b', 'c'] })).resolves.toBe(3);
		expect(apiFetchMock).toHaveBeenCalledWith('/api/admin/onboarding/assign', {
			method: 'POST',
			body: JSON.stringify({ user_ids: ['a', 'b', 'c'] }),
		});
		apiFetchMock.mockResolvedValueOnce(response(null, false));
		await expect(o.assignOnboarding({ all: true })).rejects.toThrow('Fehler');
	});
});
