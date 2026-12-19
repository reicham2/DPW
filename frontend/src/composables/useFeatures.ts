import { apiFetch } from './useApi';
import { applyFeatureFlags, config, FEATURE_IDS, type FeatureFlags, type FeatureId } from '../config';

/** German labels and explanations for the admin feature switches (System → Funktionen). */
export const FEATURE_INFO: Record<FeatureId, { title: string; hint: string }> = {
	mail: {
		title: 'Mail-Versand',
		hint: 'Mails aus Aktivitäten verschicken und Mailvorlagen verwalten.',
	},
	notification_mail: {
		title: 'Benachrichtigungen per Mail',
		hint: 'Benachrichtigungen zusätzlich als Mail zustellen. Im Browser kommen sie weiterhin an.',
	},
	forms: {
		title: 'Anmeldeformulare',
		hint: 'Formulare zu Aktivitäten, Formularvorlagen und die öffentlichen Formularseiten.',
	},
	idea_box: {
		title: 'Ideenkiste',
		hint: 'Programmideen sammeln und in Aktivitäten übernehmen.',
	},
	event_publication: {
		title: 'Website-Veröffentlichung',
		hint: 'Aktivitäten als Event auf WordPress veröffentlichen und Event-Vorlagen verwalten.',
	},
	sharing: {
		title: 'Teilen und Gastlinks',
		hint: 'Leselinks und Gastlinks für Aktivitäten. Bestehende Links funktionieren nicht mehr, solange die Funktion aus ist.',
	},
	camp: {
		title: 'Lagerplanung',
		hint: 'Lager mit Grobprogramm, Blöcken und Material planen. Der Bereich «Lager» verschwindet aus dem Menü neben DPWeb.',
	},
};

export function isFeatureEnabled(id: FeatureId): boolean {
	// Optional chaining keeps tests that mock a partial config working.
	return config.FEATURES?.[id] !== false;
}

/** Switches features on or off for everyone (admins only; the backend enforces it). */
export async function saveFeatureFlags(changes: Partial<FeatureFlags>): Promise<void> {
	const res = await apiFetch('/api/admin/features', {
		method: 'PUT',
		body: JSON.stringify(changes),
	});
	if (!res.ok) throw new Error(await res.text());
	applyFeatureFlags((await res.json()) as Record<string, unknown>);
}

export function useFeatures() {
	return { features: config.FEATURES, featureIds: FEATURE_IDS, isFeatureEnabled, saveFeatureFlags };
}
