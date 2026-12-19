// Chapters and steps of the guided onboarding tour.
// Pure data + permission filtering, so it can be unit-tested and is only
// loaded (dynamic import) while the tour runs or the help menu lists chapters.
// User-facing texts never talk about permissions: the user simply does not
// see steps or actions they cannot use.
import type { MyPermissions } from '../types';
import type { FeatureFlags } from '../config';

export interface TourContext {
	permissions: MyPermissions | null;
	readableDeptCount: number;
	writableDeptCount: number;
	wpPublishingEnabled: boolean;
	publicBaseUrlConfigured: boolean;
	isMobile: boolean;
	/** An activity the user can read, used to show the detail page; null if none. */
	sampleActivityId: string | null;
	/** Admin feature switches; a missing entry counts as enabled. */
	features?: Partial<FeatureFlags>;
}

/** Detail page of any activity (not the create form). */
export const ACTIVITY_DETAIL_PATH = '^/activities/(?!new$)[^/]+$';

export interface TourStep {
	id: string;
	title: string;
	text: string;
	/**
	 * Route to open for this step. Required so a tour started elsewhere (for
	 * example from the help menu on another page) never explains a screen over
	 * an unrelated page.
	 */
	route: string;
	/**
	 * Regular expression for other paths that also show this step's screen, so
	 * the tour stays there instead of opening `route` (e.g. the activity the user
	 * clicked instead of the sample one).
	 */
	routeMatch?: string;
	/**
	 * `data-tour` names, tried in order; the first visible element is highlighted.
	 * An entry starting with `[` is used as a CSS selector instead.
	 */
	targets?: string[];
	/** Skip the step when no target is visible (the element only exists on some layouts). */
	optional?: boolean;
	/** Keep the current page when the target is visible there (e.g. main menu links). */
	stayIfVisible?: boolean;
	/**
	 * The user clicks the highlighted element to continue; the tour does not click
	 * for them. Skipped when the element is missing.
	 */
	clickToContinue?: boolean;
	/**
	 * Lists the enabled `[data-tour-action]` elements inside the target after this
	 * intro. Disabled actions are never mentioned; the step is skipped when none is enabled.
	 */
	actionsIntro?: string;
	/** Last step of the tour: shows only «Schliessen». */
	final?: boolean;
}

export interface TourChapter {
	id: string;
	title: string;
	description: string;
	steps: TourStep[];
}

const has = (scope: string | undefined | null) => !!scope && scope !== 'none';

export function tourPermissions(ctx: TourContext) {
	const p = ctx.permissions;
	const on = (id: keyof FeatureFlags) => ctx.features?.[id] !== false;
	return {
		readActivities: ctx.readableDeptCount > 0 || has(p?.activity_read_scope),
		createActivities: ctx.writableDeptCount > 0,
		editActivities: has(p?.activity_edit_scope),
		mail: on('mail') && has(p?.mail_send_scope),
		forms: on('forms') && has(p?.form_scope),
		publish: ctx.wpPublishingEnabled && has(p?.event_publish_scope),
		share: on('sharing') && ctx.publicBaseUrlConfigured,
		ideas: on('idea_box') && has(p?.ideenkiste_scope),
		ideasAdd: on('idea_box') && has(p?.ideenkiste_add_scope),
		mailTemplates: on('mail') && has(p?.mail_templates_scope),
		formTemplates: on('forms') && has(p?.form_templates_scope),
		eventTemplates: ctx.wpPublishingEnabled && has(p?.event_templates_scope),
		camp: on('camp'),
	};
}

/** «a, b und c» */
export function joinList(items: string[]): string {
	if (items.length <= 1) return items.join('');
	return `${items.slice(0, -1).join(', ')} und ${items[items.length - 1]}`;
}

function welcomeChapter(ctx: TourContext): TourChapter {
	const can = tourPermissions(ctx);
	const menu = ['**Aktivitäten**', '**Statistik**'];
	if (can.ideas) menu.push('**Ideenkiste**');
	if (can.mailTemplates || can.formTemplates || can.eventTemplates) menu.push('**Vorlagen**');
	return {
		id: 'welcome',
		title: 'Willkommen und Navigation',
		description: 'Hauptmenü, Status, Hilfe und dein Konto.',
		steps: [
			{
				id: 'welcome-intro',
				route: '/',
				title: 'Willkommen bei DPWeb!',
				text:
					'In DPWeb planst du Aktivitäten: Programm, Material, Mails, Formulare und mehr. ' +
					'Diese Tour zeigt dir in ein paar Minuten, wie alles funktioniert. ' +
					'Mit dem X oben rechts beendest du sie jederzeit.',
			},
			{
				id: 'welcome-menu',
				route: '/',
				title: 'Hauptmenü',
				text: ctx.isMobile
					? `Über dieses Menü-Symbol öffnest du die Navigation. Dort findest du ${joinList(menu)}.`
					: `Hier wechselst du zwischen den Bereichen: ${joinList(menu)}.`,
				targets: ['nav-links', 'nav-burger'],
			},
			...(can.camp
				? [
						{
							id: 'welcome-app-switcher',
							route: '/',
							title: 'Lagerplanung',
							text:
								'Mit dem Pfeil neben **DPWeb** wechselst du zur Lagerplanung (**Lager**) und wieder zurück. ' +
								'Dort planst du ganze Lager mit Grobprogramm, Blöcken, Team und Material.',
							targets: ['app-switcher'],
							optional: true,
						},
					]
				: []),
			{
				id: 'welcome-status',
				route: '/',
				title: 'Verbindungsstatus',
				text:
					'Zeigt, ob du mit dem Server verbunden bist. Bei **Online** siehst du Änderungen anderer sofort. ' +
					'Bei **Offline** werden Änderungen erst gespeichert, wenn die Verbindung wieder steht.',
				targets: ['nav-status'],
				optional: true,
			},
			{
				id: 'welcome-help',
				route: '/',
				title: 'Hilfe',
				text:
					'Über das Fragezeichen öffnest du die Anleitung im Wiki. ' +
					'Dort startest du auch diese Tour neu, ganz oder nur ein einzelnes Kapitel.',
				targets: ['nav-help'],
			},
			{
				id: 'welcome-avatar',
				route: '/',
				title: 'Dein Konto',
				text:
					'Über deinen Avatar erreichst du **Benachrichtigungen** (die Zahl zeigt ungelesene), ' +
					'**Profil bearbeiten** und **Abmelden**.',
				targets: ['nav-avatar'],
			},
		],
	};
}

function findChapter(ctx: TourContext): TourChapter {
	const steps: TourStep[] = [
		{
			id: 'find-list',
			route: '/',
			title: 'Aktivitätenliste',
			text:
				'Auf der Startseite siehst du die Aktivitäten von heute bis in einem Monat. ' +
				'Mit den Knöpfen über und unter der Liste lädst du frühere oder spätere Aktivitäten.',
			targets: ['activity-list'],
		},
		{
			id: 'find-search',
			route: '/',
			title: 'Suchen',
			text: 'Suche nach Titel, Ort, Ziel oder verantwortlichen Personen.',
			targets: ['activity-search'],
		},
		{
			id: 'find-dates',
			route: '/',
			title: 'Zeitraum filtern',
			text: 'Mit **Von** und **Bis** zeigst du genau einen Zeitraum an. Das X setzt den Filter zurück.',
			targets: ['activity-dates'],
		},
		{
			id: 'find-mine',
			route: '/',
			title: 'Meine Verantwortung',
			text:
				'Zeigt nur Aktivitäten, für die du verantwortlich bist oder bei denen dir Material zugewiesen ist.',
			targets: ['activity-mine'],
		},
	];
	if (ctx.readableDeptCount > 1) {
		steps.push({
			id: 'find-depts',
			route: '/',
			title: 'Stufen',
			text: 'Filtere nach Stufe. DPWeb merkt sich deine Auswahl für den nächsten Besuch.',
			targets: ['activity-depts'],
		});
	}
	return {
		id: 'find',
		title: 'Aktivitäten finden',
		description: 'Liste, Suche und Filter auf der Startseite.',
		steps,
	};
}

function createChapter(ctx: TourContext): TourChapter {
	return {
		id: 'create',
		title: 'Aktivität erstellen',
		description: 'Eine neue Aktivität anlegen.',
		steps: [
			{
				id: 'create-button',
				route: '/',
				title: 'Neue Aktivität',
				text: 'Mit diesem Knopf legst du eine neue Aktivität an. **Klicke darauf**, um das Formular zu öffnen.',
				targets: ['new-activity'],
				clickToContinue: true,
			},
			{
				id: 'create-title',
				route: '/activities/new',
				title: 'Titel',
				text: 'Gib der Aktivität einen kurzen, eindeutigen Titel.',
				targets: ['create-title'],
			},
			{
				id: 'create-datetime',
				route: '/activities/new',
				title: 'Datum und Zeit',
				text: 'Datum, Start- und Endzeit. Daraus entstehen Erinnerungen und die Platzhalter in Mails.',
				targets: ['create-datetime'],
			},
			{
				id: 'create-dept',
				route: '/activities/new',
				title: 'Stufe',
				text:
					ctx.writableDeptCount > 1
						? 'Wähle, für welche Stufe die Aktivität ist.'
						: 'Hier steht die Stufe, für die die Aktivität ist. Sie ist bereits ausgewählt.',
				targets: ['create-dept'],
			},
			{
				id: 'create-thread',
				route: '/activities/new',
				title: 'Roter Faden',
				text: 'Optional: die Geschichte oder das Thema, das sich durch die Aktivität zieht.',
				targets: ['create-thread'],
			},
			{
				id: 'create-submit',
				route: '/activities/new',
				title: 'Erstellen',
				text:
					'Mit **Erstellen** speicherst du die Aktivität, wenn du sie wirklich anlegen willst. ' +
					'Danach öffnet sie sich und du ergänzt Ort, Programm, Material und mehr.',
				targets: ['create-submit'],
			},
		],
	};
}

function detailChapter(ctx: TourContext): TourChapter {
	const can = tourPermissions(ctx);
	const actions: string[] = [];
	if (can.forms) actions.push('**Formular** für An- und Abmeldungen');
	if (can.mail) actions.push('**Mail** an Eltern oder Teilnehmende');
	if (can.publish) actions.push('**Veröffentlichen** als Event auf der Website');
	actions.push('**Word-Export** zum Ausdrucken');
	if (can.share) actions.push('**Teilen** per Link');
	const editText =
		'Hier wird alles automatisch gespeichert. Du ergänzt Ort, Verantwortliche, ' +
		`**Programmpunkte**${can.ideas ? ' (auch direkt aus der Ideenkiste)' : ''}, Material, TN-Material, ` +
		'Sicherheitskonzept und Anhänge. Bearbeitet jemand anderes gerade einen Abschnitt, ist er für dich kurz gesperrt.';

	if (!ctx.sampleActivityId) {
		return {
			id: 'detail',
			title: 'Eine Aktivität im Detail',
			description: 'Aktionen, Bearbeiten und Auswertung.',
			steps: [
				{
					id: 'detail-none',
					route: '/',
					title: 'Eine Aktivität im Detail',
					text:
						'Sobald es Aktivitäten gibt, öffnest du sie per Klick in der Liste. Oben findest du die Aktionen: ' +
						`${joinList(actions)}.` +
						(can.editActivities ? ` Mit **Bearbeiten** änderst du sie. ${editText}` : ''),
				},
			],
		};
	}

	const route = `/activities/${ctx.sampleActivityId}`;
	const steps: TourStep[] = [
		{
			id: 'detail-open',
			route: '/',
			title: 'Aktivität öffnen',
			text: '**Klicke auf die markierte Aktivität**, um sie zu öffnen.',
			// Any activity in the list will do when the sample one is filtered out.
			targets: [`activity-${ctx.sampleActivityId}`, '[data-tour-activity]'],
			clickToContinue: true,
		},
		{
			id: 'detail-overview',
			route,
			routeMatch: ACTIVITY_DETAIL_PATH,
			title: 'Eine Aktivität',
			text:
				'So sieht eine Aktivität aus: oben Datum, Ort und Verantwortliche, darunter Programm, Material und Anhänge.',
		},
		{
			id: 'detail-actions',
			route,
			routeMatch: ACTIVITY_DETAIL_PATH,
			title: 'Aktionen',
			text: ctx.isMobile
				? `Unter **Aktionen** findest du: ${joinList(actions)}.`
				: `Hier findest du: ${joinList(actions)}.`,
			actionsIntro: 'Hier findest du: ',
			targets: ['detail-actions', 'detail-actions-mobile'],
		},
		{
			id: 'detail-evaluation',
			route,
			routeMatch: ACTIVITY_DETAIL_PATH,
			title: 'Auswertung',
			text:
				'Hier hältst du fest, wie die Aktivität gelaufen ist: Teilnehmende, Zeiten und was ihr nächstes Mal besser macht.',
			targets: ['detail-evaluation'],
		},
	];
	if (can.editActivities) {
		steps.push(
			{
				id: 'detail-edit',
				route,
				routeMatch: ACTIVITY_DETAIL_PATH,
				title: 'Bearbeiten',
				text: '**Klicke auf Bearbeiten**, um die Aktivität zu ändern.',
				targets: ['detail-edit'],
				clickToContinue: true,
			},
			{
				id: 'detail-editing',
				route,
				routeMatch: ACTIVITY_DETAIL_PATH,
				title: 'Bearbeitungsmodus',
				text: editText,
				targets: ['detail-edit-form'],
			},
			{
				id: 'detail-view',
				route,
				routeMatch: ACTIVITY_DETAIL_PATH,
				title: 'Zurück zur Ansicht',
				text: '**Klicke auf Ansicht**, um den Bearbeitungsmodus zu verlassen.',
				targets: ['detail-view'],
				clickToContinue: true,
			},
		);
	}
	return {
		id: 'detail',
		title: 'Eine Aktivität im Detail',
		description: 'Aktionen, Bearbeiten und Auswertung.',
		steps,
	};
}

/** Click step on a main-menu link; on mobile the menu is a drawer, so the tour navigates itself. */
function menuClickStep(ctx: TourContext, id: string, label: string, target: string): TourStep[] {
	if (ctx.isMobile) return [];
	return [
		{
			id,
			route: '/',
			stayIfVisible: true,
			title: label,
			text: `**Klicke im Menü auf ${label}**, um den Bereich zu öffnen.`,
			targets: [target],
			clickToContinue: true,
		},
	];
}

function statsChapter(ctx: TourContext): TourChapter {
	return {
		id: 'stats',
		title: 'Statistik',
		description: 'Auswertungen über vergangene Aktivitäten.',
		steps: [
			...menuClickStep(ctx, 'stats-open', 'Statistik', 'nav-stats'),
			{
				id: 'stats-toolbar',
				route: '/stats',
				title: 'Statistik',
				text:
					'Hier siehst du Zahlen zu vergangenen Aktivitäten, zum Beispiel Teilnehmende pro Stufe. ' +
					'Wähle oben den Zeitraum, der dich interessiert.',
				targets: ['stats-toolbar'],
			},
		],
	};
}

function ideasChapter(ctx: TourContext): TourChapter {
	const can = tourPermissions(ctx);
	const steps: TourStep[] = [
		...menuClickStep(ctx, 'ideas-open', 'Ideenkiste', 'nav-ideas'),
		{
			id: 'ideas-filter',
			route: '/ideas',
			title: 'Ideenkiste',
			text:
				'Die Ideenkiste sammelt bewährte Programmpunkte. Suche nach Stichworten oder filtere nach Dauer, ' +
				'um passende Ideen für deine nächste Aktivität zu finden.',
			targets: ['ideas-filter'],
		},
	];
	if (can.ideasAdd) {
		steps.push({
			id: 'ideas-add',
			route: '/ideas',
			title: 'Idee hinzufügen',
			text:
				'Mit **Neuer Eintrag** legst du eine Idee an. Programmpunkte kannst du auch direkt aus einer Aktivität in die Ideenkiste speichern.',
			targets: ['ideas-add'],
		});
	}
	return {
		id: 'ideas',
		title: 'Ideenkiste',
		description: 'Ideen finden und teilen.',
		steps,
	};
}

function templatesChapter(ctx: TourContext): TourChapter {
	const can = tourPermissions(ctx);
	const tabs: string[] = [];
	if (can.mailTemplates) tabs.push('**Mail-Vorlagen** für wiederkehrende Mails');
	if (can.formTemplates) tabs.push('**Formular-Vorlagen** für An- und Abmeldungen');
	if (can.eventTemplates) tabs.push('**Event-Vorlagen** für die Website');
	return {
		id: 'templates',
		title: 'Vorlagen',
		description: 'Vorlagen für Mails, Formulare und Events.',
		steps: [
			...menuClickStep(ctx, 'templates-open', 'Vorlagen', 'nav-templates'),
			{
				id: 'templates-tabs',
				route: '/templates',
				title: 'Vorlagen',
				text:
					`Vorlagen sparen dir Arbeit: ${joinList(tabs)}. ` +
					'Platzhalter wie Titel oder Datum werden beim Verwenden automatisch ausgefüllt.',
				targets: ['templates-tabs'],
			},
		],
	};
}

function profileChapter(): TourChapter {
	return {
		id: 'profile',
		title: 'Profil und Einstellungen',
		description: 'Anzeige und Benachrichtigungen.',
		steps: [
			{
				id: 'profile-display',
				route: '/profile',
				title: 'Anzeige',
				text:
					'Stelle ein, ob Programmzeiten in Minuten oder als Uhrzeit erscheinen, wo die Statistik angezeigt wird ' +
					'und ob DPWeb im **Dark Mode** oder **White Mode** erscheint. Dein Profil erreichst du jederzeit über deinen Avatar.',
				targets: ['profile-display'],
			},
			{
				id: 'profile-notify',
				route: '/profile',
				title: 'Benachrichtigungen',
				text:
					'Wähle, worüber du informiert wirst (zum Beispiel wenn dir eine Aktivität zugewiesen wird) und ob per Browser oder E-Mail.',
				targets: ['profile-notify'],
			},
			{
				id: 'profile-done',
				route: '/profile',
				title: 'Geschafft!',
				text:
					'Das war die Einführung. Über das Fragezeichen oben kannst du sie jederzeit wiederholen. ' +
					'Viel Spass beim Planen deiner nächsten Aktivität!',
				final: true,
			},
		],
	};
}

/** All chapters the user may see, in tour order. Chapters without access are left out. */
export function buildTourChapters(ctx: TourContext): TourChapter[] {
	const can = tourPermissions(ctx);
	const chapters: TourChapter[] = [welcomeChapter(ctx)];
	if (can.readActivities) chapters.push(findChapter(ctx));
	if (can.createActivities) chapters.push(createChapter(ctx));
	if (can.readActivities) chapters.push(detailChapter(ctx));
	chapters.push(statsChapter(ctx));
	if (can.ideas) chapters.push(ideasChapter(ctx));
	if (can.mailTemplates || can.formTemplates || can.eventTemplates) chapters.push(templatesChapter(ctx));
	chapters.push(profileChapter());
	return chapters.filter((c) => c.steps.length > 0);
}

export interface FlatTourStep extends TourStep {
	chapterId: string;
	chapterTitle: string;
}

/** Steps of one chapter, or of all chapters when chapterId is null. */
export function tourSteps(chapters: TourChapter[], chapterId: string | null): FlatTourStep[] {
	return chapters
		.filter((c) => chapterId === null || c.id === chapterId)
		.flatMap((c) => c.steps.map((s) => ({ ...s, chapterId: c.id, chapterTitle: c.title })));
}
