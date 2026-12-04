import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { defineComponent, h } from 'vue';
import { mount } from '@vue/test-utils';
import { useSavedIndicator } from './useSavedIndicator';

function setup(durationMs?: number) {
	let api!: ReturnType<typeof useSavedIndicator>;
	const wrapper = mount(
		defineComponent({
			setup() {
				api = useSavedIndicator(durationMs);
				return () => h('div');
			},
		}),
	);
	return { api, wrapper };
}

describe('useSavedIndicator', () => {
	beforeEach(() => vi.useFakeTimers());
	afterEach(() => vi.useRealTimers());

	it('shows only fields changed since the last save, then hides them', () => {
		const { api } = setup();
		api.markFieldDirty('title', 'date');
		expect(api.isFieldDirty('title')).toBe(true);

		api.showSavedIndicator();
		expect(Object.keys(api.savedFields.value).sort()).toEqual(['date', 'title']);
		expect(api.isFieldDirty('title')).toBe(false);

		vi.advanceTimersByTime(1999);
		expect(api.savedFields.value.title).toBeTypeOf('number');
		vi.advanceTimersByTime(1);
		expect(api.savedFields.value).toEqual({});
	});

	it('restarts the timer on a second save', () => {
		const { api } = setup(1000);
		api.markFieldDirty('title');
		api.showSavedIndicator();
		vi.advanceTimersByTime(800);
		api.markFieldDirty('body');
		api.showSavedIndicator();
		expect(Object.keys(api.savedFields.value)).toEqual(['body']);
		vi.advanceTimersByTime(800);
		expect(api.savedFields.value.body).toBeTypeOf('number');
		vi.advanceTimersByTime(200);
		expect(api.savedFields.value).toEqual({});
	});

	it('reset forgets pending fields and hides icons', () => {
		const { api } = setup();
		api.markFieldDirty('title');
		api.showSavedIndicator();
		api.markFieldDirty('date');
		api.resetSavedIndicator();
		expect(api.savedFields.value).toEqual({});
		api.showSavedIndicator();
		expect(api.savedFields.value).toEqual({});
	});

	it('clears its timer on unmount', () => {
		const { api, wrapper } = setup();
		api.markFieldDirty('title');
		api.showSavedIndicator();
		wrapper.unmount();
		expect(vi.getTimerCount()).toBe(0);
	});
});
