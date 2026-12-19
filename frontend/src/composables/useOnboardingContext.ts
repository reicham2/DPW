// Builds the permission context for the onboarding tour. Imported dynamically
// together with utils/onboardingSteps.ts, only while the tour UI is needed.
import { computed, onMounted, onUnmounted, ref } from 'vue';
import { user } from './useAuth';
import { usePermissions } from './usePermissions';
import { useActivities } from './useActivities';
import { config } from '../config';
import type { TourContext } from '../utils/onboardingSteps';

const MOBILE_BREAKPOINT = 768;

function todayIso() {
	const d = new Date();
	return `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}`;
}

export function useOnboardingContext() {
	const { myPermissions, fetchMyPermissions, fetchDepartments, readableDepts, writableDepts, canReadActivity } =
		usePermissions();
	const { activities, fetchActivities } = useActivities();
	const isMobile = ref(typeof window !== 'undefined' && window.innerWidth < MOBILE_BREAKPOINT);

	// Next upcoming readable activity (or the most recent past one) for the detail chapter.
	const sampleActivityId = computed(() => {
		const u = user.value;
		if (!u) return null;
		const readable = activities.value
			.filter((a) => canReadActivity(a, u.display_name, u.department))
			.sort((a, b) => (a.date < b.date ? -1 : a.date > b.date ? 1 : 0));
		const today = todayIso();
		return (readable.find((a) => a.date >= today) ?? readable[readable.length - 1])?.id ?? null;
	});

	const context = computed<TourContext>(() => ({
		permissions: myPermissions.value,
		readableDeptCount: readableDepts(user.value?.department).length,
		writableDeptCount: writableDepts(user.value?.department).length,
		wpPublishingEnabled: !!config.WP_PUBLISHING_ENABLED,
		publicBaseUrlConfigured: !!(config.PUBLIC_BASE_URL || '').trim(),
		isMobile: isMobile.value,
		sampleActivityId: sampleActivityId.value,
		features: { ...config.FEATURES },
	}));

	function onResize() {
		isMobile.value = window.innerWidth < MOBILE_BREAKPOINT;
	}

	/** Loads the data the context depends on; most of it is already cached. */
	async function loadContextData(withActivities = true) {
		await Promise.all([
			fetchMyPermissions().catch(() => null),
			fetchDepartments().catch(() => undefined),
			withActivities && activities.value.length === 0 ? fetchActivities() : Promise.resolve(),
		]);
	}

	onMounted(() => window.addEventListener('resize', onResize));
	onUnmounted(() => window.removeEventListener('resize', onResize));

	return { context, isMobile, loadContextData };
}
