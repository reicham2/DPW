import { beforeEach, describe, expect, it, vi } from 'vitest';
import type { CampFull, WsEvent } from '../types';

const { apiFetchMock, wsHandlers } = vi.hoisted(() => ({
	apiFetchMock: vi.fn(),
	wsHandlers: [] as Array<(event: WsEvent) => void>,
}));

vi.mock('./useApi', () => ({ apiFetch: apiFetchMock }));
vi.mock('./useWebSocket', () => ({
	wsAddGlobalHandler: (handler: (event: WsEvent) => void) => wsHandlers.push(handler),
}));

import { useCampLookups, useCamps } from './useCamps';

function response(data: unknown, status = 200): Response {
	return {
		ok: status < 400,
		status,
		json: vi.fn().mockResolvedValue(data),
		text: vi.fn().mockResolvedValue(JSON.stringify(data)),
	} as unknown as Response;
}

function camp(role: CampFull['my_role'] = 'member'): CampFull {
	return {
		camp: { id: 'c1', title: 'Sola' } as CampFull['camp'],
		my_role: role,
		members: [],
		periods: [{ id: 'p1', camp_id: 'c1', description: 'Hauptlager', start_date: '2027-07-10', end_date: '2027-07-12' }],
		categories: [{ id: 'k1', camp_id: 'c1', short: 'LS', name: 'Sport', color: '#4caf50', numbering_style: '1', position: 0 }],
		progress_labels: [],
		activities: [{ id: 'a1', category_id: 'k1', responsible_ids: [] } as unknown as CampFull['activities'][number]],
		schedule_entries: [{ id: 'e1', camp_id: 'c1', activity_id: 'a1', period_id: 'p1', start_offset: 1440 + 480, end_offset: 1440 + 540 }],
		day_responsibles: [],
		material_lists: [],
		material_items: [],
	};
}

describe('useCamps', () => {
	beforeEach(() => {
		apiFetchMock.mockReset();
		vi.useRealTimers();
	});

	it('loads a camp and derives numbers and rights', async () => {
		apiFetchMock.mockResolvedValueOnce(response(camp('member')));
		const { loadCamp, current } = useCamps();
		await loadCamp('c1');
		expect(apiFetchMock).toHaveBeenCalledWith('/api/camps/c1');
		expect(current.value?.camp.title).toBe('Sola');
		const { canEdit, canManage, numbers } = useCampLookups();
		expect(canEdit.value).toBe(true);
		expect(canManage.value).toBe(false);
		expect(numbers.value.get('e1')).toBe('2.1');
	});

	it('marks a missing camp instead of throwing', async () => {
		apiFetchMock.mockResolvedValueOnce(response({ error: 'Lager nicht gefunden' }, 404));
		const { loadCamp, currentMissing, current } = useCamps();
		await loadCamp('nope');
		expect(currentMissing.value).toBe(true);
		expect(current.value).toBeNull();
	});

	it('reloads after a mutation and surfaces backend errors', async () => {
		apiFetchMock.mockResolvedValueOnce(response(camp()));
		const { loadCamp, updateResource } = useCamps();
		await loadCamp('c1');
		apiFetchMock.mockResolvedValueOnce(response({ id: 'e1' })).mockResolvedValueOnce(response(camp()));
		await updateResource('schedule-entries', 'e1', { start_offset: 600, end_offset: 660 });
		expect(apiFetchMock).toHaveBeenNthCalledWith(2, '/api/camps/c1/schedule-entries/e1', {
			method: 'PATCH',
			body: JSON.stringify({ start_offset: 600, end_offset: 660 }),
		});
		expect(apiFetchMock).toHaveBeenNthCalledWith(3, '/api/camps/c1');

		apiFetchMock.mockResolvedValueOnce(response({ error: 'Keine Berechtigung' }, 403));
		await expect(updateResource('categories', 'k1', { color: '#000000' })).rejects.toThrow('Keine Berechtigung');
	});

	it('refetches the open camp when someone else changes it', async () => {
		apiFetchMock.mockResolvedValueOnce(response(camp()));
		const { loadCamp, current } = useCamps();
		await loadCamp('c1');
		vi.useFakeTimers();
		apiFetchMock.mockResolvedValueOnce(response({ ...camp(), camp: { id: 'c1', title: 'Sola neu' } }));
		wsHandlers.forEach((h) => h({ event: 'camp_changed', camp_id: 'c1', by: 'u2' }));
		await vi.advanceTimersByTimeAsync(400);
		expect(current.value?.camp.title).toBe('Sola neu');
		wsHandlers.forEach((h) => h({ event: 'camp_changed', camp_id: 'c1', by: 'u2', deleted: true }));
		expect(current.value).toBeNull();
	});
});
