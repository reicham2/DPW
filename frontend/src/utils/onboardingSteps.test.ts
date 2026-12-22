import { describe, expect, it } from 'vitest';
import type { MyPermissions } from '../types';
import { ACTIVITY_DETAIL_PATH, buildTourChapters, tourPermissions, tourSteps, type TourContext } from './onboardingSteps';

function perms(overrides: Partial<MyPermissions> = {}): MyPermissions {
	return {
		role: 'Leiter',
		activity_read_scope: 'same_dept',
		activity_create_scope: 'own_dept',
		activity_edit_scope: 'same_dept',
		mail_send_scope: 'none',
		mail_templates_scope: 'none',
		form_scope: 'none',
		form_templates_scope: 'none',
		event_templates_scope: 'none',
		event_publish_scope: 'none',
		user_dept_scope: 'none',
		user_role_scope: 'none',
		locations_manage_scope: 'none',
		materials_manage_scope: 'none',
		ideenkiste_scope: 'none',
		ideenkiste_add_scope: 'none',
		ideenkiste_delete_scope: 'none',
		dept_access: [],
		...overrides,
	} as MyPermissions;
}

function ctx(overrides: Partial<TourContext> = {}): TourContext {
	return {
		permissions: perms(),
		readableDeptCount: 1,
		writableDeptCount: 1,
		wpPublishingEnabled: false,
		publicBaseUrlConfigured: false,
		isMobile: false,
		sampleActivityId: 'a1',
		...overrides,
	};
}

const ids = (c: TourContext) => buildTourChapters(c).map((ch) => ch.id);
const allText = (c: TourContext) =>
	buildTourChapters(c)
		.flatMap((ch) => ch.steps.map((s) => `${s.title} ${s.text}`))
		.join('\n');

describe('onboarding tour chapters', () => {
	it('shows only chapters the user has access to and never an admin chapter', () => {
		expect(ids(ctx())).toEqual(['welcome', 'find', 'create', 'detail', 'stats', 'profile']);
		const full = ctx({
			permissions: perms({
				ideenkiste_scope: 'all',
				mail_templates_scope: 'all',
				user_role_scope: 'all',
				user_dept_scope: 'all',
			}),
		});
		expect(ids(full)).toEqual(['welcome', 'find', 'create', 'detail', 'stats', 'ideas', 'templates', 'profile']);
		expect(allText(full)).not.toContain('Admin');
	});

	it('drops creating and editing without write access', () => {
		const readOnly = ctx({ writableDeptCount: 0, permissions: perms({ activity_edit_scope: 'none' }) });
		expect(ids(readOnly)).not.toContain('create');
		const detail = buildTourChapters(readOnly).find((c) => c.id === 'detail')!;
		expect(detail.steps.map((s) => s.id)).not.toContain('detail-edit');
	});

	it('lists only the activity actions the user can use', () => {
		const none = allText(ctx());
		expect(none).not.toContain('**Mail**');
		expect(none).not.toContain('**Veröffentlichen**');
		expect(none).not.toContain('**Teilen**');
		const all = allText(
			ctx({
				wpPublishingEnabled: true,
				publicBaseUrlConfigured: true,
				permissions: perms({ mail_send_scope: 'own', form_scope: 'own', event_publish_scope: 'own' }),
			}),
		);
		expect(all).toContain('**Mail**');
		expect(all).toContain('**Formular**');
		expect(all).toContain('**Veröffentlichen**');
		expect(all).toContain('**Teilen**');
	});

	it('hides event templates when WordPress publishing is disabled', () => {
		const c = ctx({ permissions: perms({ event_templates_scope: 'all', mail_templates_scope: 'all' }) });
		expect(allText(c)).not.toContain('Event-Vorlagen');
		expect(allText({ ...c, wpPublishingEnabled: true })).toContain('Event-Vorlagen');
	});

	it('shows the Stufen filter only with more than one readable Stufe', () => {
		const stepIds = (c: TourContext) => tourSteps(buildTourChapters(c), 'find').map((s) => s.id);
		expect(stepIds(ctx())).not.toContain('find-depts');
		expect(stepIds(ctx({ readableDeptCount: 3 }))).toContain('find-depts');
	});

	it('explains the detail page in text when no activity exists', () => {
		const detail = buildTourChapters(ctx({ sampleActivityId: null })).find((c) => c.id === 'detail')!;
		expect(detail.steps).toHaveLength(1);
		expect(detail.steps[0].route).toBe('/');
		expect(detail.steps[0].targets).toBeUndefined();
	});

	it('gives every step a route so no step is shown over an unrelated page', () => {
		const full = ctx({
			readableDeptCount: 3,
			wpPublishingEnabled: true,
			permissions: perms({ ideenkiste_scope: 'all', ideenkiste_add_scope: 'all', mail_templates_scope: 'all' }),
		});
		for (const c of [full, ctx({ sampleActivityId: null })]) {
			const steps = tourSteps(buildTourChapters(c), null);
			expect(steps.every((s) => typeof s.route === 'string' && s.route.startsWith('/'))).toBe(true);
			expect(steps[0].route).toBe('/');
		}
	});

	it('never talks about permissions in user-facing texts', () => {
		for (const c of [ctx(), ctx({ writableDeptCount: 3 }), ctx({ sampleActivityId: null }), ctx({ isMobile: true })]) {
			expect(allText(c)).not.toMatch(/Zugriff|darfst|Berechtigung|ausgegraut|nicht verfügbar/i);
		}
	});

	it('lets the user click buttons and menu links themselves on desktop', () => {
		const clickIds = (c: TourContext) =>
			tourSteps(buildTourChapters(c), null)
				.filter((s) => s.clickToContinue)
				.map((s) => s.id);
		expect(clickIds(ctx())).toEqual(['create-button', 'detail-open', 'detail-edit', 'detail-view', 'stats-open']);
		// On mobile the main menu is a drawer, so menu links are not click steps.
		expect(clickIds(ctx({ isMobile: true }))).toEqual(['create-button', 'detail-open', 'detail-edit', 'detail-view']);
		const readOnly = ctx({ permissions: perms({ activity_edit_scope: 'none' }) });
		expect(clickIds(readOnly)).not.toContain('detail-edit');
	});

	it('ends with a single closing step and points to the help menu', () => {
		const steps = tourSteps(buildTourChapters(ctx()), null);
		const last = steps[steps.length - 1];
		expect(last.final).toBe(true);
		expect(steps.filter((s) => s.final)).toHaveLength(1);
		expect(last.text).toContain('Fragezeichen');
		expect(allText(ctx())).toContain('Dark Mode');
	});

	it('keeps the detail chapter on whichever activity the user opened', () => {
		const steps = tourSteps(buildTourChapters(ctx()), 'detail');
		const open = steps.find((s) => s.id === 'detail-open');
		// Falls back to any listed activity when the sample one is filtered out of the list.
		expect(open?.targets).toContain('[data-tour-activity]');
		const later = steps.filter((s) => s.id !== 'detail-open');
		expect(later.every((s) => s.routeMatch === ACTIVITY_DETAIL_PATH)).toBe(true);
		const match = new RegExp(ACTIVITY_DETAIL_PATH);
		expect(match.test('/activities/abc-123')).toBe(true);
		expect(match.test('/activities/new')).toBe(false);
		expect(match.test('/activities/abc/forms')).toBe(false);
	});

	it('skips the connection status where the layout hides it', () => {
		const status = tourSteps(buildTourChapters(ctx()), null).find((s) => s.id === 'welcome-status');
		expect(status?.optional).toBe(true);
	});

	it('flattens one chapter or the whole tour', () => {
		const chapters = buildTourChapters(ctx());
		expect(tourSteps(chapters, 'stats').every((s) => s.chapterId === 'stats')).toBe(true);
		expect(tourSteps(chapters, null).length).toBe(chapters.reduce((n, c) => n + c.steps.length, 0));
	});
});

describe('camp app switcher step', () => {
	it('points at the switcher next to the logo', () => {
		const step = tourSteps(buildTourChapters(ctx()), null).find((s) => s.id === 'welcome-app-switcher');
		expect(step?.targets).toEqual(['app-switcher']);
		expect(step?.optional).toBe(true);
	});

	it('is left out when the camp planning is switched off', () => {
		const steps = tourSteps(buildTourChapters({ ...ctx(), features: { camp: false } }), null);
		expect(steps.some((s) => s.id === 'welcome-app-switcher')).toBe(false);
	});
});

describe('feature switches in the tour', () => {
	it('drops actions and chapters of switched-off features', () => {
		const ctx = {
			permissions: {
				mail_send_scope: 'all',
				form_scope: 'all',
				ideenkiste_scope: 'all',
				ideenkiste_add_scope: 'all',
				mail_templates_scope: 'all',
				form_templates_scope: 'all',
			} as never,
			readableDeptCount: 1,
			writableDeptCount: 1,
			wpPublishingEnabled: false,
			publicBaseUrlConfigured: true,
			isMobile: false,
			sampleActivityId: 'a1',
		};
		const on = tourPermissions(ctx);
		expect(on.mail && on.forms && on.ideas && on.share).toBe(true);
		const off = tourPermissions({ ...ctx, features: { mail: false, forms: false, idea_box: false, sharing: false } });
		expect(off).toMatchObject({ mail: false, forms: false, ideas: false, ideasAdd: false, share: false, mailTemplates: false, formTemplates: false });
	});
});
