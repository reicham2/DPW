// State of the guided onboarding tour. Kept deliberately small: the tour UI
// (OnboardingTour.vue) and the step definitions (utils/onboardingSteps.ts) are
// only loaded via dynamic import while the welcome card or the tour is shown.
import { computed, ref, watch } from 'vue';
import { apiFetch } from './useApi';
import { user } from './useAuth';
import { wsAddGlobalHandler } from './useWebSocket';
import type { User } from '../types';

interface StoredTourState {
	active: boolean;
	chapterId: string | null;
	stepIndex: number;
}

const tourActive = ref(false);
/** null = the whole tour, otherwise a single chapter id. */
const tourChapterId = ref<string | null>(null);
const tourStepIndex = ref(0);
/** "Später" hides the welcome card for this browser session only. */
const promptDismissed = ref(false);

const PROMPT_SESSION_KEY = 'dpw:onboarding-later';

function storageKey(userId: string) {
	return `dpw:onboarding:${userId}`;
}

function readStored(userId: string): StoredTourState | null {
	try {
		const raw = localStorage.getItem(storageKey(userId));
		if (!raw) return null;
		const parsed = JSON.parse(raw) as StoredTourState;
		if (typeof parsed?.active !== 'boolean') return null;
		return parsed;
	} catch {
		return null;
	}
}

function persist() {
	const id = user.value?.id;
	if (!id) return;
	try {
		if (!tourActive.value) localStorage.removeItem(storageKey(id));
		else
			localStorage.setItem(
				storageKey(id),
				JSON.stringify({
					active: true,
					chapterId: tourChapterId.value,
					stepIndex: tourStepIndex.value,
				} satisfies StoredTourState),
			);
	} catch {
		// localStorage can be unavailable (private mode / browser policy)
	}
}

watch([tourActive, tourChapterId, tourStepIndex], persist);

// Restore a running tour after a reload and reset state on logout/user switch.
watch(
	() => user.value?.id,
	(id) => {
		tourActive.value = false;
		tourChapterId.value = null;
		tourStepIndex.value = 0;
		try {
			promptDismissed.value = sessionStorage.getItem(PROMPT_SESSION_KEY) === '1';
		} catch {
			promptDismissed.value = false;
		}
		if (!id) return;
		const stored = readStored(id);
		if (stored?.active) {
			tourChapterId.value = stored.chapterId;
			tourStepIndex.value = Math.max(0, stored.stepIndex || 0);
			tourActive.value = true;
		}
	},
	{ immediate: true },
);

wsAddGlobalHandler((event) => {
	if (event.event !== 'onboarding_assigned' || !user.value) return;
	user.value.onboarding_pending = true;
	promptDismissed.value = false;
	try {
		sessionStorage.removeItem(PROMPT_SESSION_KEY);
	} catch {
		// ignore
	}
});

const promptVisible = computed(
	() => !!user.value?.onboarding_pending && !tourActive.value && !promptDismissed.value,
);
/** True while any onboarding UI must be shown; App.vue loads the tour only then. */
const onboardingUiNeeded = computed(() => !!user.value && (tourActive.value || promptVisible.value));

async function setOnboardingPending(pending: boolean) {
	const res = await apiFetch('/api/me', {
		method: 'PATCH',
		body: JSON.stringify({ onboarding_pending: pending }),
	});
	if (!res.ok) throw new Error(await res.text());
	const updated = (await res.json()) as User;
	if (user.value) user.value.onboarding_pending = updated.onboarding_pending ?? pending;
}

function startTour(chapterId: string | null = null) {
	tourChapterId.value = chapterId;
	tourStepIndex.value = 0;
	tourActive.value = true;
}

/** Ends the tour. Finishing or closing it counts as done for the pending flag. */
async function endTour() {
	tourActive.value = false;
	tourChapterId.value = null;
	tourStepIndex.value = 0;
	if (user.value?.onboarding_pending) {
		try {
			await setOnboardingPending(false);
		} catch {
			// Not critical: the welcome card simply appears again next time.
		}
	}
}

function postponePrompt() {
	promptDismissed.value = true;
	try {
		sessionStorage.setItem(PROMPT_SESSION_KEY, '1');
	} catch {
		// ignore
	}
}

async function dismissPrompt() {
	promptDismissed.value = true;
	await setOnboardingPending(false);
}

/** Admin: assign the tour again to all users or to the given user ids. */
async function assignOnboarding(target: { all: true } | { user_ids: string[] }): Promise<number> {
	const res = await apiFetch('/api/admin/onboarding/assign', {
		method: 'POST',
		body: JSON.stringify(target),
	});
	if (!res.ok) throw new Error(await res.text());
	const data = (await res.json()) as { assigned: number };
	return data.assigned;
}

export function useOnboarding() {
	return {
		tourActive,
		tourChapterId,
		tourStepIndex,
		promptVisible,
		onboardingUiNeeded,
		startTour,
		endTour,
		postponePrompt,
		dismissPrompt,
		assignOnboarding,
	};
}
