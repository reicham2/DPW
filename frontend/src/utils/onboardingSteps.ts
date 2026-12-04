// Chapters and steps of the guided onboarding tour.
// Pure data + permission filtering, so it can be unit-tested and is only
// loaded (dynamic import) while the tour runs or the profile lists chapters.
import type { MyPermissions } from '../types';

export interface TourContext {
	permissions: MyPermissions | null;
	readableDeptCount: number;
	writableDeptCount: number;
	wpPublishingEnabled: boolean;
	publicBaseUrlConfigured: boolean;
	isMobile: boolean;
	/** An activity the user can read, used to show the detail page; null if none. */
	sampleActivityId: string | null;
}

export interface TourStep {
	id: string;
	title: string;
	text: string;
	/**
	 * Route to open for this step. Required so a tour started elsewhere (for
	 * example from the profile) never explains a screen over an unrelated page.
	 */
	route: string;
	/** `data-tour` names, tried in order; the first visible element is highlighted. */
	targets?: string[];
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
	return {
		readActivities: ctx.readableDeptCount > 0 || has(p?.activity_read_scope),
		createActivities: ctx.writableDeptCount > 0,
		editActivities: has(p?.activity_edit_scope),
		mail: has(p?.mail_send_scope),
		forms: has(p?.form_scope),
		publish: ctx.wpPublishingEnabled && has(p?.event_publish_scope),
		share: ctx.publicBaseUrlConfigured,
		ideas: has(p?.ideenkiste_scope),
		ideasAdd: has(p?.ideenkiste_add_scope),
		mailTemplates: has(p?.mail_templates_scope),
		formTemplates: has(p?.form_templates_scope),
		eventTemplates: ctx.wpPublishingEnabled && has(p?.event_templates_scope),
	};
}

function list(items: string[]): string {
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
					'In DPWeb planst du die Aktivitäten deiner Stufe: Programm, Material, Mails, Formulare und mehr. ' +
					'Diese Tour zeigt dir in ein paar Minuten alles, worauf du Zugriff hast. ' +
					'Du kannst sie jederzeit beenden und im Profil neu starten, ganz oder nur einzelne Kapitel.',
			},
			{
				id: 'welcome-menu',
				route: '/',
				title: 'Hauptmenü',
				text: ctx.isMobile
					? `Über dieses Menü-Symbol öffnest du die Navigation. Dort findest du ${list(menu)}.`
					: `Hier wechselst du zwischen den Bereichen: ${list(menu)}.`,
				targets: ['nav-links', 'nav-burger'],
			},
			{
				id: 'welcome-status',
				route: '/',
				title: 'Verbindungsstatus',
				text:
					'Zeigt, ob du mit dem Server verbunden bist. Bei **Online** siehst du Änderungen anderer sofort. ' +
					'Bei **Offline** werden Änderungen erst gespeichert, wenn die Verbindung wieder steht.',
				targets: ['nav-status'],
			},
			{
				id: 'welcome-help',
				route: '/',
				title: 'Hilfe',
				text: 'Das Fragezeichen öffnet die Anleitung im Wiki mit weiteren Erklärungen.',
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
				'Mit den Knöpfen über und unter der Liste lädst du frühere oder spätere Aktivitäten. ' +
				'Ein Klick auf eine Karte öffnet die Aktivität.',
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
				text: 'Mit diesem Knopf legst du eine neue Aktivität an. Wir schauen uns das Formular gemeinsam an.',
				targets: ['new-activity'],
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
						? 'Wähle, für welche Stufe die Aktivität ist. Du siehst nur Stufen, für die du planen darfst.'
						: 'Deine Stufe ist bereits ausgewählt, weil du nur für diese planen darfst.',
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
					'Erst mit **Erstellen** wird die Aktivität gespeichert. Die Tour drückt nichts für dich. ' +
					'Danach öffnet sich die Aktivität und du ergänzt Ort, Programm, Material und mehr.',
				targets: ['create-submit'],
			},
		],
	};
}

function detailChapter(ctx: TourContext): TourChapter {
	const can = tourPermissions(ctx);
	const actions: string[] = [];
	if (can.forms) actions.push('**Formular** für An- und Abmeldungen');
	if (can.mail) actions.push('**Mail** an die Eltern oder Teilnehmenden');
	if (can.publish) actions.push('**Veröffentlichen** als Event auf der Website');
	actions.push('**Word-Export** zum Ausdrucken');
	if (can.share) actions.push('**Teilen** per Link');
	const editText =
		'Im Bearbeitungsmodus wird alles automatisch gespeichert. Du ergänzt Ort, Verantwortliche, ' +
		`**Programmpunkte**${can.ideas ? ' (auch direkt aus der Ideenkiste)' : ''}, Material, TN-Material, ` +
		'Sicherheitskonzept und Anhänge. Bearbeitet jemand anderes gerade einen Abschnitt, ist er für dich kurz gesperrt. ' +
		'Mit **Ansicht** kehrst du zurück.';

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
						'Sobald es Aktivitäten gibt, öffnest du sie per Klick. Oben findest du die Aktionen: ' +
						`${list(actions)}. ` +
						(can.editActivities ? `Mit **Bearbeiten** änderst du sie. ${editText}` : ''),
				},
			],
		};
	}

	const route = `/activities/${ctx.sampleActivityId}`;
	const steps: TourStep[] = [
		{
			id: 'detail-overview',
			route,
			title: 'Eine Aktivität',
			text:
				'So sieht eine Aktivität aus: oben Datum, Ort und Verantwortliche, darunter Programm, Material und Anhänge.',
		},
		{
			id: 'detail-actions',
			route,
			title: 'Aktionen',
			text: ctx.isMobile
				? `Unter **Aktionen** findest du: ${list(actions)}.`
				: `Hier findest du: ${list(actions)}. Ausgegraute Knöpfe sind für diese Aktivität nicht verfügbar.`,
			targets: ['detail-actions', 'detail-actions-mobile'],
		},
		{
			id: 'detail-evaluation',
			route,
			title: 'Auswertung',
			text:
				'Ab dem Tag der Aktivität hältst du hier fest, wie es gelaufen ist: Teilnehmende, Zeiten und was ihr nächstes Mal besser macht.',
			targets: ['detail-evaluation'],
		},
	];
	if (can.editActivities) {
		steps.push({
			id: 'detail-edit',
			route,
			title: 'Bearbeiten',
			text: editText,
			targets: ['detail-edit'],
		});
	}
	return {
		id: 'detail',
		title: 'Eine Aktivität im Detail',
		description: 'Aktionen, Bearbeiten und Auswertung.',
		steps,
	};
}

function statsChapter(): TourChapter {
	return {
		id: 'stats',
		title: 'Statistik',
		description: 'Auswertungen über vergangene Aktivitäten.',
		steps: [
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
			{
				id: 'templates-tabs',
				route: '/templates',
				title: 'Vorlagen',
				text:
					`Vorlagen sparen dir Arbeit: ${list(tabs)}. ` +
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
		description: 'Anzeige, Benachrichtigungen und diese Tour.',
		steps: [
			{
				id: 'profile-display',
				route: '/profile',
				title: 'Anzeige',
				text:
					'Stelle ein, ob Programmzeiten in Minuten oder als Uhrzeit erscheinen, wo die Statistik angezeigt wird und ob DPWeb hell oder dunkel ist.',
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
				id: 'profile-tour',
				route: '/profile',
				title: 'Tour wiederholen',
				text: 'Hier startest du diese Tour jederzeit neu, ganz oder nur ein einzelnes Kapitel.',
				targets: ['profile-tour'],
			},
			{
				id: 'profile-done',
				route: '/profile',
				title: 'Geschafft!',
				text: 'Das war die Einführung. Viel Spass beim Planen deiner nächsten Aktivität!',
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
	chapters.push(statsChapter());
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
