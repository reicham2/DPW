/**
 * Runtime configuration – values are injected by the container entrypoint
 * via /config.js (see docker-entrypoint.sh).  During local `vite dev` the
 * fallback reads from import.meta.env so the .env workflow still works.
 */

import { reactive } from 'vue';

/** Admin-switchable features (System → Funktionen); mirrors backend utils/features.cpp. */
export const FEATURE_IDS = [
	'mail',
	'notification_mail',
	'forms',
	'idea_box',
	'event_publication',
	'sharing',
	'camp',
] as const;
export type FeatureId = (typeof FEATURE_IDS)[number];
/** true = for everyone, 'admin' = only system administrators, false = off. */
export type FeatureMode = boolean | 'admin';
export type FeatureFlags = Record<FeatureId, FeatureMode>;

interface AppConfig {
	AZURE_CLIENT_ID: string;
	AZURE_TENANT_ID: string;
	AUTOSAVE_INTERVAL: number;
	AUTOSAVE_DEBOUNCE: boolean;
	MIDATA_WEATHER_REFRESH_INTERVAL: number;
	MIDATA_ENABLED: boolean;
	WP_PUBLISHING_ENABLED: boolean;
	GITHUB_BUG_REPORT_ENABLED: boolean;
	WP_URL: string;
	PUBLIC_BASE_URL: string;
	/** Feature switches; every feature is on until the server says otherwise. */
	FEATURES: FeatureFlags;
	/** The signed-in user is a system administrator (sees admin-only features). */
	FEATURE_ADMIN: boolean;
}

interface RuntimeConfigUpdate {
	autosaveIntervalMs?: number;
	autosaveDebounce?: boolean;
	midataWeatherRefreshIntervalMs?: number;
	midataEnabled?: boolean;
	wpPublishingEnabled?: boolean;
	githubBugReportEnabled?: boolean;
	wpUrl?: string;
	publicBaseUrl?: string;
	features?: Partial<Record<string, unknown>>;
}

const w = window as unknown as { __APP_CONFIG__?: Record<string, string> };

export const config = reactive<AppConfig>({
	AZURE_CLIENT_ID:
		w.__APP_CONFIG__?.AZURE_CLIENT_ID ??
		import.meta.env.VITE_AZURE_CLIENT_ID ??
		import.meta.env.VITE_MSAL_CLIENT_ID ??
		'',
	AZURE_TENANT_ID:
		w.__APP_CONFIG__?.AZURE_TENANT_ID ??
		import.meta.env.VITE_AZURE_TENANT_ID ??
		import.meta.env.VITE_MSAL_TENANT_ID ??
		'',
	AUTOSAVE_INTERVAL:
		Number(
			w.__APP_CONFIG__?.AUTOSAVE_INTERVAL ??
				import.meta.env.VITE_AUTOSAVE_INTERVAL,
		) || 1500,
	AUTOSAVE_DEBOUNCE:
		(w.__APP_CONFIG__?.AUTOSAVE_DEBOUNCE ??
			import.meta.env.VITE_AUTOSAVE_DEBOUNCE ??
			'true') !== 'false',
	MIDATA_WEATHER_REFRESH_INTERVAL:
		Number(
			w.__APP_CONFIG__?.MIDATA_WEATHER_REFRESH_INTERVAL ??
				import.meta.env.VITE_MIDATA_WEATHER_REFRESH_INTERVAL,
		) || 900000,
	MIDATA_ENABLED: false,
	WP_PUBLISHING_ENABLED: false,
	GITHUB_BUG_REPORT_ENABLED: false,
	WP_URL: w.__APP_CONFIG__?.WP_URL ?? '',
	PUBLIC_BASE_URL: w.__APP_CONFIG__?.DPW_PUBLIC_URL ?? '',
	FEATURES: Object.fromEntries(FEATURE_IDS.map((id) => [id, true])) as FeatureFlags,
	FEATURE_ADMIN: false,
});

// WordPress publishing needs both the WordPress credentials and the feature switch.
let wpConfigured = false;
function syncWpPublishing(): void {
	config.WP_PUBLISHING_ENABLED = wpConfigured && config.FEATURES.event_publication !== false;
}

/** Applies a `{ mail: true, forms: false, camp: 'admin', … }` map from the server; unknown keys are ignored. */
export function applyFeatureFlags(features: Partial<Record<string, unknown>> | null | undefined): void {
	if (!features || typeof features !== 'object') return;
	for (const id of FEATURE_IDS) {
		const v = features[id];
		if (typeof v === 'boolean' || v === 'admin') config.FEATURES[id] = v;
	}
	syncWpPublishing();
}

export function applyRuntimeConfig(update: RuntimeConfigUpdate): void {
	if (
		typeof update.autosaveIntervalMs === 'number' &&
		Number.isFinite(update.autosaveIntervalMs)
	) {
		config.AUTOSAVE_INTERVAL = Math.max(
			250,
			Math.floor(update.autosaveIntervalMs),
		);
	}
	if (typeof update.autosaveDebounce === 'boolean') {
		config.AUTOSAVE_DEBOUNCE = update.autosaveDebounce;
	}
	if (
		typeof update.midataWeatherRefreshIntervalMs === 'number' &&
		Number.isFinite(update.midataWeatherRefreshIntervalMs)
	) {
		config.MIDATA_WEATHER_REFRESH_INTERVAL = Math.max(
			10000,
			Math.floor(update.midataWeatherRefreshIntervalMs),
		);
	}
	if (typeof update.midataEnabled === 'boolean') {
		config.MIDATA_ENABLED = update.midataEnabled;
	}
	if (typeof update.wpPublishingEnabled === 'boolean') {
		wpConfigured = update.wpPublishingEnabled;
		syncWpPublishing();
	}
	if (update.features) applyFeatureFlags(update.features);
	if (typeof update.githubBugReportEnabled === 'boolean') {
		config.GITHUB_BUG_REPORT_ENABLED = update.githubBugReportEnabled;
	}
	if (typeof update.wpUrl === 'string') {
		config.WP_URL = update.wpUrl;
	}
	if (typeof update.publicBaseUrl === 'string') {
		const normalized = update.publicBaseUrl.trim().replace(/\/+$/, '');
		config.PUBLIC_BASE_URL = normalized;
	}
}
