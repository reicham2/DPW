import { apiFetch } from './useApi';
import type { ActivityImportConfig, ActivityImportItem } from '../utils/activityImport';

export interface ActivityImportBatch {
	id: string;
	file_name: string;
	created_by_name: string;
	activity_count: number;
	remaining_count: number;
	modified_count: number;
	created_at: string;
	undo_until: string;
	can_undo: boolean;
	undone_at: string | null;
	undone_by_name: string | null;
	undone_count: number | null;
	publish_events: boolean;
	publication_count: number;
	published_count: number;
	website_sync_running: boolean;
	website_sync_finished_at: string | null;
	pending_website_deletions: number;
}

/** Settings plus read-only context for the import page. */
export interface ActivityImportConfigResponse extends ActivityImportConfig {
	wp_configured?: boolean;
	default_event_template_departments?: string[];
}

export interface ActivityImportResult {
	batch_id: string | null;
	created_count: number;
	skipped_count: number;
	undo_days: number;
	publish_events: boolean;
}

async function errorMessage(res: Response): Promise<string> {
	const text = await res.text();
	try {
		const parsed = JSON.parse(text) as { error?: unknown };
		if (typeof parsed.error === 'string' && parsed.error) return parsed.error;
	} catch {
		// Not JSON: fall back to the raw body.
	}
	return text || `Fehler ${res.status}`;
}

async function request<T>(url: string, init: RequestInit = {}): Promise<T> {
	const res = await apiFetch(url, init);
	if (!res.ok) throw new Error(await errorMessage(res));
	return (await res.json()) as T;
}

export function useActivityImport() {
	return {
		fetchConfig: () => request<ActivityImportConfigResponse>('/api/admin/activity-import/config'),
		saveConfig: (config: ActivityImportConfig) =>
			request<ActivityImportConfig>('/api/admin/activity-import/config', {
				method: 'PUT',
				body: JSON.stringify(config),
			}),
		/** Duplicate flags aligned with the given items. */
		checkDuplicates: async (items: ActivityImportItem[]) => {
			const result = await request<{ items: Array<ActivityImportItem & { duplicate: boolean }> }>(
				'/api/admin/activity-import/preview',
				{ method: 'POST', body: JSON.stringify({ items }) },
			);
			return result.items.map((item) => item.duplicate);
		},
		importActivities: (fileName: string, items: ActivityImportItem[], publishEvents = false) =>
			request<ActivityImportResult>('/api/admin/activity-import', {
				method: 'POST',
				body: JSON.stringify({ file_name: fileName, items, publish_events: publishEvents }),
			}),
		fetchBatches: () =>
			request<{ batches: ActivityImportBatch[]; undo_days: number }>('/api/admin/activity-import/batches'),
		retryWebsiteSync: (id: string) =>
			request<{ started: boolean }>(
				`/api/admin/activity-import/batches/${encodeURIComponent(id)}/website-sync`,
				{ method: 'POST' },
			),
		undoBatch: (id: string) =>
			request<{ deleted_count: number; website_events_to_remove: number }>(
				`/api/admin/activity-import/batches/${encodeURIComponent(id)}/undo`,
				{ method: 'POST' },
			),
	};
}
