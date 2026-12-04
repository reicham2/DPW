import { onUnmounted, ref } from 'vue';

/**
 * Per-field "gespeichert" indicator for autosaving forms.
 *
 * Mark fields as changed with `markFieldDirty()`, call `showSavedIndicator()`
 * after a successful save, and render
 * `<span v-if="savedFields[name]" class="field-saved-icon" :key="savedFields[name]">`.
 * Each saved field gets a fresh timestamp key so the fade animation restarts.
 */
export function useSavedIndicator(durationMs = 2000) {
	const savedFields = ref<Record<string, number>>({});
	const dirtyFields = new Set<string>();
	let timer: ReturnType<typeof setTimeout> | null = null;

	function clearTimer() {
		if (timer) clearTimeout(timer);
		timer = null;
	}

	function markFieldDirty(...fields: string[]) {
		for (const field of fields) dirtyFields.add(field);
	}

	function isFieldDirty(field: string): boolean {
		return dirtyFields.has(field);
	}

	/** Show the icon for every field changed since the last save. */
	function showSavedIndicator() {
		clearTimer();
		const now = Date.now();
		const snapshot: Record<string, number> = {};
		for (const field of dirtyFields) snapshot[field] = now;
		dirtyFields.clear();
		savedFields.value = snapshot;
		timer = setTimeout(() => {
			timer = null;
			savedFields.value = {};
		}, durationMs);
	}

	/** Forget pending changes and hide all icons (use on cancel/reload). */
	function resetSavedIndicator() {
		clearTimer();
		dirtyFields.clear();
		savedFields.value = {};
	}

	onUnmounted(clearTimer);

	return {
		savedFields,
		markFieldDirty,
		isFieldDirty,
		showSavedIndicator,
		resetSavedIndicator,
	};
}
