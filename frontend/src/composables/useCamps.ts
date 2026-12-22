import { computed, ref } from 'vue';
import type { CampFull, CampRole, CampScheduleEntry, CampSummary, WsEvent } from '../types';
import { entryNumbers, sortedPeriods } from '../utils/campProgram';
import { apiFetch } from './useApi';
import { wsAddGlobalHandler } from './useWebSocket';

/** Camp planning state and API calls (camp.<domain>). */

export type CampResourceKind =
	| 'periods'
	| 'categories'
	| 'progress-labels'
	| 'activities'
	| 'schedule-entries'
	| 'material-lists'
	| 'material-items'
	| 'posts';

const camps = ref<CampSummary[]>([]);
const campsLoading = ref(false);
const current = ref<CampFull | null>(null);
const currentLoading = ref(false);
const currentMissing = ref(false);
let reloadTimer: ReturnType<typeof setTimeout> | null = null;

async function json<T>(res: Response): Promise<T> {
	if (!res.ok) throw new Error(await res.text());
	return res.status === 204 ? (undefined as T) : ((await res.json()) as T);
}

function campPath(id: string, rest = ''): string {
	return `/api/camps/${encodeURIComponent(id)}${rest}`;
}

async function fetchCamps(): Promise<void> {
	campsLoading.value = true;
	try {
		camps.value = await json<CampSummary[]>(await apiFetch('/api/camps'));
	} finally {
		campsLoading.value = false;
	}
}

async function createCamp(input: {
	title: string;
	short_title?: string;
	motto?: string;
	department?: string | null;
	period: { description?: string; start_date: string; end_date: string };
}): Promise<CampFull> {
	const full = await json<CampFull>(await apiFetch('/api/camps', { method: 'POST', body: JSON.stringify(input) }));
	void fetchCamps().catch(() => undefined);
	return full;
}

async function loadCamp(id: string, quiet = false): Promise<void> {
	if (!quiet) {
		currentLoading.value = true;
		if (current.value?.camp.id !== id) current.value = null;
	}
	try {
		const res = await apiFetch(campPath(id));
		if (res.status === 404) {
			currentMissing.value = true;
			current.value = null;
			return;
		}
		currentMissing.value = false;
		current.value = await json<CampFull>(res);
	} finally {
		if (!quiet) currentLoading.value = false;
	}
}

function reloadCurrent(): Promise<void> {
	return current.value ? loadCamp(current.value.camp.id, true) : Promise.resolve();
}

function requireCampId(): string {
	if (!current.value) throw new Error('Kein Lager geladen');
	return current.value.camp.id;
}

async function mutate<T>(path: string, method: string, body?: unknown): Promise<T> {
	const res = await apiFetch(path, { method, body: body === undefined ? undefined : JSON.stringify(body) });
	const out = await json<T>(res);
	await reloadCurrent();
	return out;
}

const updateCamp = (patch: Record<string, unknown>) => mutate(campPath(requireCampId()), 'PATCH', patch);

async function deleteCamp(): Promise<void> {
	const id = requireCampId();
	await json(await apiFetch(campPath(id), { method: 'DELETE' }));
	current.value = null;
	camps.value = camps.value.filter((c) => c.id !== id);
}

function createResource<T = Record<string, unknown>>(kind: CampResourceKind, body: Record<string, unknown>) {
	return mutate<T>(campPath(requireCampId(), `/${kind}`), 'POST', body);
}

function updateResource<T = Record<string, unknown>>(kind: CampResourceKind, id: string, patch: Record<string, unknown>) {
	return mutate<T>(campPath(requireCampId(), `/${kind}/${encodeURIComponent(id)}`), 'PATCH', patch);
}

function deleteResource(kind: CampResourceKind, id: string) {
	return mutate<void>(campPath(requireCampId(), `/${kind}/${encodeURIComponent(id)}`), 'DELETE');
}

const addMember = (userId: string, role: CampRole) =>
	mutate(campPath(requireCampId(), '/members'), 'POST', { user_id: userId, role });
/** Uploads one image to a Lagerdraht post (same formats and size as program images). */
async function uploadPostImage(postId: string, file: File) {
	const bytes = new Uint8Array(await file.arrayBuffer());
	let binary = '';
	for (let i = 0; i < bytes.length; i += 0x8000) binary += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
	return mutate<{ id: string; filename: string }>(
		campPath(requireCampId(), `/posts/${encodeURIComponent(postId)}/images`),
		'POST',
		{ filename: file.name || 'bild', content_type: file.type, data: btoa(binary) },
	);
}
const deletePostImage = (imageId: string) =>
	mutate<void>(campPath(requireCampId(), `/post-images/${encodeURIComponent(imageId)}`), 'DELETE');

/** Publishes or updates the Lagerdraht on the website; WordPress runs in the background. */
/** publishAt: undefined keeps a planned time, null publishes now, an ISO time schedules the post. */
const publishPostWebsite = (postId: string, publishAt?: string | null) =>
	mutate<{ wp_status: string; wp_publish_at: string | null }>(
		campPath(requireCampId(), `/posts/${encodeURIComponent(postId)}/website`),
		'PUT',
		publishAt === undefined ? {} : { publish_at: publishAt },
	);
const unpublishPostWebsite = (postId: string) =>
	mutate<void>(campPath(requireCampId(), `/posts/${encodeURIComponent(postId)}/website`), 'DELETE');

/** Adds every member of a department (Stufe) who is not in the team yet. */
const addDepartmentMembers = (department: string, role: CampRole) =>
	mutate<{ added: number }>(campPath(requireCampId(), '/members'), 'POST', { department, role });
const updateMember = (userId: string, role: CampRole) =>
	mutate(campPath(requireCampId(), `/members/${encodeURIComponent(userId)}`), 'PATCH', { role });
const removeMember = (userId: string) =>
	mutate<void>(campPath(requireCampId(), `/members/${encodeURIComponent(userId)}`), 'DELETE');
const setDayResponsibles = (periodId: string, dayOffset: number, userIds: string[]) =>
	mutate(campPath(requireCampId(), '/day-responsibles'), 'PUT', {
		period_id: periodId,
		day_offset: dayOffset,
		user_ids: userIds,
	});

/** Live updates: refetch the open camp (debounced) when someone else changed it. */
export function handleCampEvent(event: WsEvent): void {
	if (event.event !== 'camp_changed') return;
	if (current.value?.camp.id === event.camp_id) {
		if (event.deleted) {
			current.value = null;
			currentMissing.value = true;
		} else {
			if (reloadTimer) clearTimeout(reloadTimer);
			reloadTimer = setTimeout(() => {
				reloadTimer = null;
				void reloadCurrent().catch(() => undefined);
			}, 300);
		}
	}
	if (camps.value.length) void fetchCamps().catch(() => undefined);
}
wsAddGlobalHandler(handleCampEvent);

export function useCamps() {
	return {
		camps,
		campsLoading,
		fetchCamps,
		createCamp,
		current,
		currentLoading,
		currentMissing,
		loadCamp,
		reloadCurrent,
		updateCamp,
		deleteCamp,
		createResource,
		updateResource,
		deleteResource,
		addMember,
		addDepartmentMembers,
		uploadPostImage,
		deletePostImage,
		publishPostWebsite,
		unpublishPostWebsite,
		updateMember,
		removeMember,
		setDayResponsibles,
	};
}

/** Derived lookups for the open camp, shared by the camp screens. */
export function useCampLookups() {
	const canEdit = computed(() => current.value?.my_role === 'manager' || current.value?.my_role === 'member');
	const canManage = computed(() => current.value?.my_role === 'manager');
	const categoryById = computed(() => new Map((current.value?.categories ?? []).map((c) => [c.id, c])));
	const memberById = computed(() => new Map((current.value?.members ?? []).map((m) => [m.user_id, m])));
	const activityById = computed(() => new Map((current.value?.activities ?? []).map((a) => [a.id, a])));
	const labelById = computed(() => new Map((current.value?.progress_labels ?? []).map((l) => [l.id, l])));
	const periods = computed(() => sortedPeriods(current.value?.periods ?? []));
	const numbers = computed(() => (current.value ? entryNumbers(current.value) : new Map<string, string>()));
	const entriesByActivity = computed(() => {
		const map = new Map<string, CampScheduleEntry[]>();
		for (const e of current.value?.schedule_entries ?? []) {
			if (!map.has(e.activity_id)) map.set(e.activity_id, []);
			map.get(e.activity_id)!.push(e);
		}
		return map;
	});
	return { canEdit, canManage, categoryById, memberById, activityById, labelById, periods, numbers, entriesByActivity };
}
